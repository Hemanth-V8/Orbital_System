const http = require("http");
const fs = require("fs");
const path = require("path");
const { spawn } = require("child_process");

const ROOT_DIR = path.resolve(__dirname, "..");
const PUBLIC_DIR = path.join(__dirname, "public");
const PORT = Number(process.env.ORBITAL_GUI_PORT || 4173);

const QEMU_ARGS = [
  "-machine",
  "mps2-an385",
  "-cpu",
  "cortex-m3",
  "-kernel",
  "output/OrbitalSystem.out",
  "-monitor",
  "none",
  "-nographic",
  "-serial",
  "stdio",
];

let qemuProcess = null;
let qemuBuffer = "";
let clients = [];
let recentLines = [];

function stripAnsi(value) {
  return value.replace(/\x1b\[[0-9;?]*[A-Za-z]/g, "");
}

function sendEvent(client, event, payload) {
  client.write(`event: ${event}\n`);
  client.write(`data: ${JSON.stringify(payload)}\n\n`);
}

function broadcast(event, payload) {
  clients.forEach((client) => sendEvent(client, event, payload));
}

function addLine(rawLine) {
  const cleanLine = stripAnsi(rawLine).trim();

  if (cleanLine.length === 0) {
    return;
  }

  const line = {
    raw: rawLine,
    text: cleanLine,
    timestamp: Date.now(),
  };

  recentLines.push(line);

  if (recentLines.length > 250) {
    recentLines.shift();
  }

  broadcast("line", line);
}

function handleQemuChunk(chunk) {
  qemuBuffer += chunk.toString("utf8");
  qemuBuffer = qemuBuffer.replace(/\r/g, "\n");

  let newlineIndex = qemuBuffer.indexOf("\n");

  while (newlineIndex !== -1) {
    const line = qemuBuffer.slice(0, newlineIndex);
    qemuBuffer = qemuBuffer.slice(newlineIndex + 1);
    addLine(line);
    newlineIndex = qemuBuffer.indexOf("\n");
  }
}

function startQemu() {
  if (qemuProcess !== null) {
    return { ok: true, message: "Simulation already running." };
  }

  const kernelPath = path.join(ROOT_DIR, "output", "OrbitalSystem.out");

  if (!fs.existsSync(kernelPath)) {
    return {
      ok: false,
      message: "output/OrbitalSystem.out was not found. Run make first.",
    };
  }

  recentLines = [];
  qemuBuffer = "";

  qemuProcess = spawn("qemu-system-arm", QEMU_ARGS, {
    cwd: ROOT_DIR,
    stdio: ["pipe", "pipe", "pipe"],
  });

  qemuProcess.stdout.on("data", handleQemuChunk);
  qemuProcess.stderr.on("data", handleQemuChunk);

  qemuProcess.on("error", (error) => {
    addLine(`GUI bridge error: ${error.message}`);
    qemuProcess = null;
    broadcast("status", getStatus());
  });

  qemuProcess.on("exit", (code, signal) => {
    addLine(`QEMU stopped (code=${code}, signal=${signal || "none"})`);
    qemuProcess = null;
    broadcast("status", getStatus());
  });

  broadcast("status", getStatus());
  return { ok: true, message: "Simulation started." };
}

function stopQemu() {
  if (qemuProcess === null) {
    return { ok: true, message: "Simulation is not running." };
  }

  qemuProcess.kill("SIGINT");
  return { ok: true, message: "Stopping simulation." };
}

function sendCommand(command) {
  if (qemuProcess === null || qemuProcess.stdin.destroyed) {
    return { ok: false, message: "Simulation is not running." };
  }

  const trimmedCommand = String(command || "").trim();

  if (trimmedCommand.length === 0) {
    return { ok: false, message: "Command is empty." };
  }

  qemuProcess.stdin.write(`${trimmedCommand}\r`);
  return { ok: true, message: `Sent command: ${trimmedCommand}` };
}

function getStatus() {
  return {
    running: qemuProcess !== null,
    recentLineCount: recentLines.length,
  };
}

function sendJson(response, statusCode, payload) {
  response.writeHead(statusCode, {
    "Content-Type": "application/json",
    "Cache-Control": "no-store",
  });
  response.end(JSON.stringify(payload));
}

function readRequestBody(request) {
  return new Promise((resolve) => {
    let body = "";

    request.on("data", (chunk) => {
      body += chunk.toString("utf8");
    });

    request.on("end", () => resolve(body));
  });
}

function serveStatic(request, response) {
  const requestUrl = new URL(request.url, `http://${request.headers.host}`);
  const safePath = path.normalize(decodeURIComponent(requestUrl.pathname)).replace(/^(\.\.[/\\])+/, "");
  const filePath = path.join(PUBLIC_DIR, safePath === "/" ? "index.html" : safePath);

  if (!filePath.startsWith(PUBLIC_DIR)) {
    response.writeHead(403);
    response.end("Forbidden");
    return;
  }

  fs.readFile(filePath, (error, data) => {
    if (error) {
      response.writeHead(404);
      response.end("Not found");
      return;
    }

    const extension = path.extname(filePath).toLowerCase();
    const contentType = {
      ".html": "text/html; charset=utf-8",
      ".css": "text/css; charset=utf-8",
      ".js": "text/javascript; charset=utf-8",
      ".json": "application/json; charset=utf-8",
      ".svg": "image/svg+xml",
    }[extension] || "application/octet-stream";

    response.writeHead(200, {
      "Content-Type": contentType,
      "Cache-Control": "no-store",
    });
    response.end(data);
  });
}

const server = http.createServer(async (request, response) => {
  const requestUrl = new URL(request.url, `http://${request.headers.host}`);

  if (request.method === "GET" && requestUrl.pathname === "/events") {
    response.writeHead(200, {
      "Content-Type": "text/event-stream",
      "Cache-Control": "no-cache",
      Connection: "keep-alive",
    });

    clients.push(response);
    sendEvent(response, "status", getStatus());
    recentLines.forEach((line) => sendEvent(response, "line", line));

    request.on("close", () => {
      clients = clients.filter((client) => client !== response);
    });
    return;
  }

  if (request.method === "GET" && requestUrl.pathname === "/api/status") {
    sendJson(response, 200, getStatus());
    return;
  }

  if (request.method === "POST" && requestUrl.pathname === "/api/start") {
    sendJson(response, 200, startQemu());
    return;
  }

  if (request.method === "POST" && requestUrl.pathname === "/api/stop") {
    sendJson(response, 200, stopQemu());
    return;
  }

  if (request.method === "POST" && requestUrl.pathname === "/api/command") {
    const body = await readRequestBody(request);
    let payload = {};

    try {
      payload = JSON.parse(body || "{}");
    } catch (error) {
      sendJson(response, 400, { ok: false, message: "Invalid JSON payload." });
      return;
    }

    const result = sendCommand(payload.command);
    sendJson(response, result.ok ? 200 : 409, result);
    return;
  }

  serveStatic(request, response);
});

server.listen(PORT, () => {
  console.log(`Orbital GUI bridge running at http://localhost:${PORT}`);
  console.log("Run make before starting the simulation if output/OrbitalSystem.out is missing.");
});

process.on("SIGINT", () => {
  if (qemuProcess !== null) {
    qemuProcess.kill("SIGINT");
  }

  process.exit(0);
});
