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
.DEFAULT_GOAL := all
.PHONY: all help doctor configure build clean run smoke test stages todo check clangd arch menuconfig projects format format-check
# Use recursive Make rather than a Python wrapper so -n/-B and the jobserver
# reach the actual compiler rules. Reading 1.3 must not require a special mode.
all:
ifeq ($(wildcard $(NEMU_HOME)/src/nemu-main.c),)
	@echo 'NEMU sources missing; run bash init.sh nemu (lecture 0.6).' >&2
	@exit 2
else
	$(MAKE) -C "$(NEMU_HOME)"
endif
# Match the default build without removing configuration or fetching projects.
clean:
ifneq ($(wildcard $(NEMU_HOME)/src/nemu-main.c),)
	$(MAKE) -C "$(NEMU_HOME)" clean
else
	@echo 'NEMU sources not initialized; nothing to clean.'
endif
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
ifeq ($(if $(TARGET),$(TARGET),nemu),nemu)
build: all
else
build:
	@./lab build $(TARGET) $(if $(ARCH),--arch $(ARCH),)
endif
run:
	@./lab run
smoke:
	@./lab smoke
clangd:
	@./lab clangd
format:
	@git ls-files -z --cached --others --exclude-standard -- '*.c' '*.h' '*.cc' '*.cpp' '*.hpp' | xargs -0 -r clang-format -i
format-check:
	@git ls-files -z --cached --others --exclude-standard -- '*.c' '*.h' '*.cc' '*.cpp' '*.hpp' | xargs -0 -r clang-format --dry-run --Werror
test:
	@./lab test
stages:
	@./lab stages
todo:
	@./lab todo $(STAGE)
check:
	@./lab check $(STAGE) $(if $(CASE),--case $(CASE),) $(if $(LIST),--list,)
endif
