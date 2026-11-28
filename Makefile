# Common environment for lecture-compatible subprojects, with no Git side effects.
ICS_HOME := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
export NEMU_HOME := $(ICS_HOME)/nemu
export AM_HOME := $(ICS_HOME)/abstract-machine
export NAVY_HOME := $(ICS_HOME)/navy-apps

# NEMU's native.mk calls this hook. In the self-study edition it is intentional
# that compiling never stages, commits or syncs the user's working tree.
define git_commit
endef

# This file is also included by NEMU. Do not inject root targets there.
ifeq ($(abspath $(CURDIR)),$(ICS_HOME))
.DEFAULT_GOAL := help
.PHONY: help doctor configure build run smoke test stages todo check clangd arch menuconfig projects
help:
	@./lab --help
projects:
	@./lab projects
arch:
	@./lab arch
menuconfig:
	@./lab menuconfig
doctor:
	@./lab doctor
configure:
	@./lab configure $(if $(PROFILE),$(PROFILE),pa1) $(if $(ISA),--isa $(ISA),) $(if $(FORCE),--force,)
build:
	@./lab build $(if $(TARGET),$(TARGET),nemu) $(if $(ARCH),--arch $(ARCH),)
run:
	@./lab run
smoke:
	@./lab smoke
clangd:
	@./lab clangd
test:
	@./lab test
stages:
	@./lab stages
todo:
	@./lab todo $(STAGE)
check:
	@./lab check $(STAGE)
endif
