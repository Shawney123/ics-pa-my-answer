NAME = libc
CFLAGS = -DNO_FLOATING_POINT -DHAVE_INITFINI_ARRAY
# Newlib 3.3 contains legacy BSD calls hidden on bare-metal targets.
# Keep the diagnostics visible but do not apply this exception to student code.
CFLAGS += -Wno-error=implicit-function-declaration
CFLAGS += -U_FORTIFY_SOURCE  # fix compile error on ubuntu
SRCS = $(shell find src/ -name "*.c" -o -name "*.S" -o -name "*.cpp")
include $(NAVY_HOME)/Makefile
