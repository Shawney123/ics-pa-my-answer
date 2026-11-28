REPO_PATH = repo
ifeq ($(wildcard repo/LICENSE.TXT),)
  $(error Missing compiler-rt: run ./lab fetch compiler-rt at the workspace root)
endif

NAME = compiler-rt
SRCS = $(shell find repo/ -name "*.c")
include $(NAVY_HOME)/Makefile
