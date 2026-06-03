const subsystemDefinitions = [
  { key: "TEMP", command: "temp", label: "Temperature", unit: "C", min: 0, max: 150, warning: 66, critical: 80, value: 50 },
  { key: "BAT", command: "battery", label: "Battery", unit: "%", min: 0, max: 100, warning: 30, critical: 15, inverse: true, value: 61 },
  { key: "COM", command: "comm", label: "Communication", unit: "lvl", min: 0, max: 2, warning: 1, critical: 2, value: 0, select: true },
  { key: "CPU", command: "cpu", label: "CPU Load", unit: "%", min: 0, max: 100, warning: 71, critical: 90, value: 37 },
  { key: "MEM", command: "memory", label: "Memory", unit: "%", min: 0, max: 100, warning: 71, critical: 90, value: 42 },
  { key: "RAD", command: "radiation", label: "Radiation", unit: "rad", min: 0, max: 150, warning: 51, critical: 80, value: 17 },
];

const state = {
  running: false,
  subsystems: new Map(),
  events: [],
  terminalLines: [],
  history: [],
  watchdogRestarts: 0,
};

const elements = {
  connectionState: document.getElementById("connectionState"),
  simulationState: document.getElementById("simulationState"),
  missionTime: document.getElementById("missionTime"),
  startButton: document.getElementById("startButton"),
  stopButton: document.getElementById("stopButton"),
  overallState: document.getElementById("overallState"),
  activeEmergencies: document.getElementById("activeEmergencies"),
  warningCount: document.getElementById("warningCount"),
  watchdogRestarts: document.getElementById("watchdogRestarts"),
  subsystemGrid: document.getElementById("subsystemGrid"),
  controlGrid: document.getElementById("controlGrid"),
  eventList: document.getElementById("eventList"),
  terminalOutput: document.getElementById("terminalOutput"),
  manualCommandForm: document.getElementById("manualCommandForm"),
  manualCommandInput: document.getElementById("manualCommandInput"),
  clearEventsButton: document.getElementById("clearEventsButton"),
  clearTerminalButton: document.getElementById("clearTerminalButton"),
  historyCanvas: document.getElementById("historyCanvas"),
};

subsystemDefinitions.forEach((definition) => {
  state.subsystems.set(definition.key, {
    ...definition,
    state: "NORMAL",
    emergency: false,
    monitorInterval: 2000,
  });
});

function getSubsystemState(definition, value) {
  if (definition.inverse) {
    if (value <= definition.critical) return "CRITICAL";
    if (value <= definition.warning) return "WARNING";
    return "NORMAL";
  }

  if (value >= definition.critical) return "CRITICAL";
  if (value >= definition.warning) return "WARNING";
  return "NORMAL";
}

function getStateClass(currentState) {
  if (currentState === "CRITICAL") return "state-critical";
  if (currentState === "WARNING") return "state-warning";
  return "state-normal";
}

function getStateColor(currentState) {
  if (currentState === "CRITICAL") return "var(--red)";
  if (currentState === "WARNING") return "var(--yellow)";
  return "var(--green)";
}

function getRangePercent(subsystem) {
  const range = subsystem.max - subsystem.min || 1;
  return Math.max(0, Math.min(100, ((subsystem.value - subsystem.min) / range) * 100));
}

function renderSubsystems() {
  elements.subsystemGrid.innerHTML = "";

  state.subsystems.forEach((subsystem) => {
    const card = document.createElement("article");
    const stateClass = getStateClass(subsystem.state);
    const percent = getRangePercent(subsystem);

    card.className = "subsystem-card";
    card.innerHTML = `
      <header>
        <div class="subsystem-name">${subsystem.label}</div>
        <span class="state-pill ${stateClass}">${subsystem.state}</span>
      </header>
      <div class="subsystem-value">${subsystem.value}<span class="unit">${subsystem.unit}</span></div>
      <div class="gauge-track"><div class="gauge-fill" style="width:${percent}%; background:${getStateColor(subsystem.state)}"></div></div>
      <div class="subsystem-meta">
        <div><span>Warning</span><strong>${subsystem.warning}${subsystem.unit}</strong></div>
        <div><span>Critical</span><strong>${subsystem.critical}${subsystem.unit}</strong></div>
        <div><span>Monitor</span><strong>${subsystem.monitorInterval} ms</strong></div>
        <div><span>Emergency</span><strong>${subsystem.emergency ? "ACTIVE" : "clear"}</strong></div>
      </div>
    `;

    elements.subsystemGrid.appendChild(card);
  });
}

function renderControls() {
  elements.controlGrid.innerHTML = "";

  state.subsystems.forEach((subsystem) => {
    const card = document.createElement("article");
    const inputId = `input-${subsystem.key}`;
    const rangeId = `range-${subsystem.key}`;

    card.className = "control-card";

    if (subsystem.select) {
      card.innerHTML = `
        <header>
          <label for="${inputId}">${subsystem.label}</label>
          <span>${subsystem.command} &lt;value&gt;</span>
        </header>
        <div class="control-row">
          <select id="${inputId}">
            <option value="0">0 - Healthy</option>
            <option value="1">1 - Degraded</option>
            <option value="2">2 - Failed</option>
          </select>
          <input id="${rangeId}" type="number" min="0" max="2" step="1" value="${subsystem.value}" />
          <button data-apply="${subsystem.key}">Apply</button>
        </div>
      `;
    } else {
      card.innerHTML = `
        <header>
          <label for="${rangeId}">${subsystem.label}</label>
          <span>${subsystem.command} &lt;value&gt;</span>
        </header>
        <div class="control-row">
          <input id="${rangeId}" type="range" min="${subsystem.min}" max="${subsystem.max}" step="1" value="${subsystem.value}" />
          <input id="${inputId}" type="number" min="${subsystem.min}" max="${subsystem.max}" step="1" value="${subsystem.value}" />
          <button data-apply="${subsystem.key}">Apply</button>
        </div>
      `;
    }

    elements.controlGrid.appendChild(card);

    const rangeInput = document.getElementById(rangeId);
    const numberInput = document.getElementById(inputId);

    if (subsystem.select) {
      numberInput.value = String(subsystem.value);
      rangeInput.value = String(subsystem.value);
      numberInput.addEventListener("change", () => {
        rangeInput.value = numberInput.value;
      });
      rangeInput.addEventListener("change", () => {
        numberInput.value = rangeInput.value;
      });
    } else {
      rangeInput.addEventListener("input", () => {
        numberInput.value = rangeInput.value;
      });
      numberInput.addEventListener("input", () => {
        rangeInput.value = numberInput.value;
      });
    }
  });
}

async function sendCommand(command) {
  const response = await fetch("/api/command", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ command }),
  });

  const result = await response.json();

  if (!result.ok) {
    addLocalEvent("LOCAL", "COMMAND", result.message);
  }
}

async function postAction(url) {
  const response = await fetch(url, { method: "POST" });
  const result = await response.json();
  addLocalEvent("LOCAL", "BRIDGE", result.message);
}

function addLocalEvent(time, severity, message) {
  state.events.unshift({ time, severity, message });

  if (state.events.length > 80) {
    state.events.pop();
  }

  renderEvents();
}

function renderEvents() {
  elements.eventList.innerHTML = "";

  if (state.events.length === 0) {
    const empty = document.createElement("div");
    empty.className = "event-row";
    empty.innerHTML = `<span class="event-time">standby</span><span class="event-severity state-normal">READY</span><span>No mission events yet.</span>`;
    elements.eventList.appendChild(empty);
    return;
  }

  state.events.forEach((event) => {
    const row = document.createElement("div");
    row.className = "event-row";
    row.innerHTML = `
      <span class="event-time">${event.time}</span>
      <span class="event-severity ${getSeverityClass(event.severity)}">${event.severity}</span>
      <span>${event.message}</span>
    `;
    elements.eventList.appendChild(row);
  });
}

function getSeverityClass(severity) {
  if (severity === "CRITICAL") return "state-critical";
  if (severity === "WARNING") return "state-warning";
  if (severity === "RECOVERY") return "state-normal";
  if (severity === "WATCHDOG") return "state-watchdog";
  return "";
}

function renderTerminal() {
  elements.terminalOutput.textContent = state.terminalLines.slice(-180).join("\n");
  elements.terminalOutput.scrollTop = elements.terminalOutput.scrollHeight;
}

function updateSummary() {
  let criticalCount = 0;
  let warningCount = 0;
  let emergencyCount = 0;

  state.subsystems.forEach((subsystem) => {
    if (subsystem.state === "CRITICAL") criticalCount += 1;
    if (subsystem.state === "WARNING") warningCount += 1;
    if (subsystem.emergency) emergencyCount += 1;
  });

  const overall = criticalCount > 0 ? "CRITICAL" : warningCount > 0 ? "WARNING" : "NORMAL";
  elements.overallState.textContent = overall;
  elements.overallState.className = getStateClass(overall);
  elements.activeEmergencies.textContent = String(emergencyCount);
  elements.warningCount.textContent = String(warningCount);
  elements.watchdogRestarts.textContent = String(state.watchdogRestarts);
}

function updateSubsystem(key, value) {
  const subsystem = state.subsystems.get(key);

  if (!subsystem) return;

  subsystem.value = value;
  subsystem.state = getSubsystemState(subsystem, value);
  subsystem.monitorInterval = subsystem.state === "CRITICAL" ? 250 : subsystem.state === "WARNING" ? 500 : 2000;
}

function applyLogLine(line) {
  state.terminalLines.push(line.text);

  if (state.terminalLines.length > 400) {
    state.terminalLines.shift();
  }

  const telemetryMatch = line.text.match(/t=(\d+\.\d+)s\s+TELEMETRY\s+TEMP=(\d+)C\s+BAT=(\d+)%\s+COM=(\d+)\s+CPU=(\d+)%\s+MEM=(\d+)%\s+RAD=(\d+)rad/);

  if (telemetryMatch) {
    elements.missionTime.textContent = `t=${telemetryMatch[1]}s`;
    updateSubsystem("TEMP", Number(telemetryMatch[2]));
    updateSubsystem("BAT", Number(telemetryMatch[3]));
    updateSubsystem("COM", Number(telemetryMatch[4]));
    updateSubsystem("CPU", Number(telemetryMatch[5]));
    updateSubsystem("MEM", Number(telemetryMatch[6]));
    updateSubsystem("RAD", Number(telemetryMatch[7]));
    pushHistory(Number(telemetryMatch[1]));
  }

  const eventMatch = line.text.match(/t=(\d+\.\d+)s\s+(INFO|WARNING|CRITICAL|RECOVERY|WATCHDOG)\s+(.+)/);

  if (eventMatch) {
    const [, time, severity, message] = eventMatch;
    elements.missionTime.textContent = `t=${time}s`;
    applyEventSideEffects(message);

    if (severity !== "INFO") {
      addLocalEvent(`t=${time}s`, severity, message);
    }
  }

  renderTerminal();
  renderSubsystems();
  updateSummary();
  drawHistory();
}

function applyEventSideEffects(message) {
  const stateMatch = message.match(/(Temperature|Battery|Communication|CPU|Memory|Radiation) subsystem state changed to (NORMAL|WARNING|CRITICAL) \(value=(\d+)\)/);
  const recoveryMatch = message.match(/(Temperature|Battery|Communication|CPU|Memory|Radiation) subsystem recovered/);
  const valueSetMatch = message.match(/(Temperature|Battery|Communication|CPU|Memory|Radiation) value set to (\d+)/);
  const mitigationMatch = message.match(/(Temperature|Battery|Communication|CPU|Memory|Radiation) mitigation adjusted value to (\d+)/);
  const emergencyCreatedMatch = message.match(/(Thermal|Battery|Communication|CPU|Memory|Radiation).* task created/);
  const emergencyCompletedMatch = message.match(/(Thermal|Battery|Communication|CPU|Memory|Radiation).* task completed/);
  const watchdogRestartMatch = message.match(/Watchdog restarted/);

  if (stateMatch) {
    const subsystem = findSubsystemByName(stateMatch[1]);
    if (subsystem) {
      subsystem.value = Number(stateMatch[3]);
      subsystem.state = stateMatch[2];
    }
  }

  if (recoveryMatch) {
    const subsystem = findSubsystemByName(recoveryMatch[1]);
    if (subsystem) {
      subsystem.state = "NORMAL";
      subsystem.emergency = false;
    }
  }

  if (valueSetMatch) {
    const subsystem = findSubsystemByName(valueSetMatch[1]);
    if (subsystem) {
      subsystem.value = Number(valueSetMatch[2]);
      subsystem.state = getSubsystemState(subsystem, subsystem.value);
    }
  }

  if (mitigationMatch) {
    const subsystem = findSubsystemByName(mitigationMatch[1]);
    if (subsystem) {
      subsystem.value = Number(mitigationMatch[2]);
      subsystem.state = getSubsystemState(subsystem, subsystem.value);
    }
  }

  if (emergencyCreatedMatch) {
    const subsystem = findSubsystemFromEmergencyWord(emergencyCreatedMatch[1]);
    if (subsystem) subsystem.emergency = true;
  }

  if (emergencyCompletedMatch) {
    const subsystem = findSubsystemFromEmergencyWord(emergencyCompletedMatch[1]);
    if (subsystem) subsystem.emergency = false;
  }

  if (watchdogRestartMatch) {
    state.watchdogRestarts += 1;
  }
}

function findSubsystemByName(name) {
  const normalized = name === "Communication" ? "COM" : name === "Temperature" ? "TEMP" : name === "Battery" ? "BAT" : name === "Radiation" ? "RAD" : name.toUpperCase().slice(0, 3);
  return state.subsystems.get(normalized);
}

function findSubsystemFromEmergencyWord(word) {
  if (word === "Thermal") return state.subsystems.get("TEMP");
  if (word === "Battery") return state.subsystems.get("BAT");
  if (word === "Communication") return state.subsystems.get("COM");
  if (word === "CPU") return state.subsystems.get("CPU");
  if (word === "Memory") return state.subsystems.get("MEM");
  if (word === "Radiation") return state.subsystems.get("RAD");
  return null;
}

function pushHistory(time) {
  const snapshot = { time };

  state.subsystems.forEach((subsystem, key) => {
    snapshot[key] = subsystem.value;
  });

  state.history.push(snapshot);

  if (state.history.length > 80) {
    state.history.shift();
  }
}

function drawHistory() {
  const canvas = elements.historyCanvas;
  const context = canvas.getContext("2d");
  const width = canvas.width;
  const height = canvas.height;
  const padding = 28;

  context.clearRect(0, 0, width, height);
  context.fillStyle = "rgba(255,255,255,0.035)";
  context.fillRect(0, 0, width, height);

  context.strokeStyle = "rgba(255,255,255,0.08)";
  context.lineWidth = 1;

  for (let index = 0; index < 5; index += 1) {
    const y = padding + ((height - padding * 2) * index) / 4;
    context.beginPath();
    context.moveTo(padding, y);
    context.lineTo(width - padding, y);
    context.stroke();
  }

  const series = [
    ["TEMP", "#ff5f6d", 150],
    ["BAT", "#70f2a4", 100],
    ["CPU", "#55dffb", 100],
    ["RAD", "#d58cff", 150],
  ];

  if (state.history.length < 2) {
    return;
  }

  series.forEach(([key, color, max]) => {
    context.strokeStyle = color;
    context.lineWidth = 2;
    context.beginPath();

    state.history.forEach((point, index) => {
      const x = padding + ((width - padding * 2) * index) / (state.history.length - 1);
      const y = height - padding - (Math.min(point[key] || 0, max) / max) * (height - padding * 2);

      if (index === 0) context.moveTo(x, y);
      else context.lineTo(x, y);
    });

    context.stroke();
  });
}

async function initializeEvents() {
  const source = new EventSource("/events");

  source.addEventListener("open", () => {
    elements.connectionState.textContent = "Connected";
  });

  source.addEventListener("error", () => {
    elements.connectionState.textContent = "Reconnecting";
  });

  source.addEventListener("status", (event) => {
    const payload = JSON.parse(event.data);
    state.running = payload.running;
    elements.simulationState.textContent = payload.running ? "Running" : "Stopped";
  });

  source.addEventListener("line", (event) => {
    applyLogLine(JSON.parse(event.data));
  });
}

function attachEventHandlers() {
  elements.startButton.addEventListener("click", () => postAction("/api/start"));
  elements.stopButton.addEventListener("click", () => postAction("/api/stop"));

  document.addEventListener("click", (event) => {
    const commandButton = event.target.closest("[data-command]");
    const applyButton = event.target.closest("[data-apply]");

    if (commandButton) {
      sendCommand(commandButton.dataset.command);
    }

    if (applyButton) {
      const subsystem = state.subsystems.get(applyButton.dataset.apply);
      const input = document.getElementById(`input-${subsystem.key}`);
      const value = Number(input.value);
      sendCommand(`${subsystem.command} ${value}`);
    }
  });

  elements.manualCommandForm.addEventListener("submit", (event) => {
    event.preventDefault();
    const command = elements.manualCommandInput.value.trim();

    if (command.length > 0) {
      sendCommand(command);
      elements.manualCommandInput.value = "";
    }
  });

  elements.clearEventsButton.addEventListener("click", () => {
    state.events = [];
    renderEvents();
  });

  elements.clearTerminalButton.addEventListener("click", () => {
    state.terminalLines = [];
    renderTerminal();
  });
}

renderSubsystems();
renderControls();
renderEvents();
drawHistory();
attachEventHandlers();
initializeEvents();
