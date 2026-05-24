OUTPUT_DIR := output
IMAGE := OrbitalSystem.out

FREERTOS_ROOT := ../FreeRTOS_Exmaples
KERNEL_DIR := $(FREERTOS_ROOT)/FreeRTOS_Source
KERNEL_PORT_DIR := $(KERNEL_DIR)/portable/GCC/ARM_CM3
KERNEL_MEM_DIR := $(KERNEL_DIR)/portable/MemMang
EXAMPLE_DIR := $(FREERTOS_ROOT)/Examples/Example001
EXAMPLE_GCC_DIR := $(EXAMPLE_DIR)/GCC
SUPPORTING_FUNCTIONS_DIR := $(FREERTOS_ROOT)/Supporting_Functions

CC := arm-none-eabi-gcc
LD := arm-none-eabi-gcc
SIZE := arm-none-eabi-size

INCLUDE_DIRS := -Iinclude \
                -I$(KERNEL_DIR)/include \
                -I$(KERNEL_PORT_DIR) \
                -I$(EXAMPLE_DIR) \
                -I$(SUPPORTING_FUNCTIONS_DIR)

CFLAGS := $(INCLUDE_DIRS) \
          -nostartfiles \
          -ffreestanding \
          -mthumb \
          -mcpu=cortex-m3 \
          -Wall \
          -Wextra \
          -g3 \
          -O0 \
          -ffunction-sections \
          -fdata-sections \
          -MMD \
          -MP

SOURCE_FILES := src/main.c \
                src/system_data.c \
                src/global_handles.c \
                src/logger.c \
                src/monitor.c \
                src/emergency_manager.c \
                src/command_handler.c \
                src/watchdog.c \
                $(KERNEL_DIR)/tasks.c \
                $(KERNEL_DIR)/list.c \
                $(KERNEL_DIR)/queue.c \
                $(KERNEL_DIR)/event_groups.c \
                $(KERNEL_MEM_DIR)/heap_4.c \
                $(KERNEL_PORT_DIR)/port.c \
                $(EXAMPLE_GCC_DIR)/startup_gcc.c \
                $(EXAMPLE_GCC_DIR)/printf-stdarg.c \
                $(SUPPORTING_FUNCTIONS_DIR)/supporting_functions.c

OBJECTS := $(patsubst %.c,$(OUTPUT_DIR)/%.o,$(notdir $(SOURCE_FILES)))
DEPENDENCIES := $(OBJECTS:.o=.d)

VPATH := src \
         $(KERNEL_DIR) \
         $(KERNEL_MEM_DIR) \
         $(KERNEL_PORT_DIR) \
         $(EXAMPLE_GCC_DIR) \
         $(SUPPORTING_FUNCTIONS_DIR)

.PHONY: all clean

all: $(OUTPUT_DIR)/$(IMAGE)

$(OUTPUT_DIR):
	@mkdir -p $(OUTPUT_DIR)

$(OUTPUT_DIR)/%.o: %.c Makefile | $(OUTPUT_DIR)
	@mkdir -p $(OUTPUT_DIR)
	$(CC) $(CFLAGS) -MF"$(@:.o=.d)" -MT $@ -c $< -o $@

$(OUTPUT_DIR)/$(IMAGE): $(OBJECTS) $(EXAMPLE_GCC_DIR)/mps2_m3.ld
	$(LD) $(OBJECTS) $(CFLAGS) \
		-Xlinker --gc-sections \
		-Xlinker -T $(EXAMPLE_GCC_DIR)/mps2_m3.ld \
		-Xlinker -Map=$(OUTPUT_DIR)/OrbitalSystem.map \
		-specs=nano.specs \
		-specs=nosys.specs \
		-specs=rdimon.specs \
		-o $@
	$(SIZE) $@

clean:
	rm -rf $(OUTPUT_DIR)

-include $(DEPENDENCIES)
