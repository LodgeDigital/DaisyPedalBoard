# Display bring-up for the ER-TFTM0784-2 (LT7683 + SSD2828 + GT911) on a Daisy Seed.
#
#   make clean && make STAGE=0     (STAGE 0..4, see README.md)
#   make program-dfu               (Seed in DFU/bootloader mode)
#
# Uses the libDaisy bundled with the pedal firmware (already built there).
TARGET = display_bringup
STAGE ?= 0
C_DEFS += -DSTAGE=$(STAGE)

CPP_SOURCES = display_bringup.cpp

LIBDAISY_DIR = ../GuitarPedal/dependencies/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile
