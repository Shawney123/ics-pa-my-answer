#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
eval "$(./lab env)"
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
if [[ ! -f nemu/.config ]]; then
  ./lab configure pa2-headless --isa riscv32
fi
for setting in 'ISA="riscv32"' TARGET_NATIVE_ELF=y ENGINE_INTERPRETER=y HAS_SERIAL=y HAS_TIMER=y HAS_KEYBOARD=y HAS_VGA=y; do
  if ! grep -Fxq "CONFIG_$setting" nemu/.config; then
    echo "Missing CONFIG_$setting. Check nemu/.config or run ./lab configure pa2-headless --isa riscv32 --force" >&2
    exit 1
  fi
done
if grep -Eq '^CONFIG_(RVE|DIFFTEST)=y' nemu/.config; then
  echo 'This system test requires RV32IM with DiffTest disabled.' >&2
  exit 1
fi

make -s -C nemu
make -s -C nanos-lite ARCH=riscv32-nemu update
logs=nanos-lite/build/rv32-selftest
mkdir -p "$logs"
for app in /bin/dummy /bin/file-test /bin/cpp-test selftest; do
  make -s -C nanos-lite ARCH=riscv32-nemu insert-arg mainargs="$app"
  log="$logs/${app##*/}.log"
  trap 'echo "Failed: $app ($log)" >&2; tail -40 "$log" >&2' ERR
  timeout 30 nemu/build/riscv32-nemu-interpreter -b \
    nanos-lite/build/nanos-lite-riscv32-nemu.bin >"$log" 2>&1
  grep -q 'HIT GOOD TRAP' "$log"
  case $app in
    /bin/file-test) grep -Fq 'PASS!!!' "$log" ;;
    /bin/cpp-test)
      awk '/Hello, Project-N!/ {a=NR} /Hello world!/ {b=NR} /Goodbye, Project-N!/ {c=NR}
           END {exit !(a && a < b && b < c)}' "$log" ;;
    selftest)
      for mark in 'PASS A' 'PASS B' 'EXEC PASS'; do grep -Fxq "$mark" "$log"; done
      for id in 1 2; do grep -Eq "process $id: timer preemptions=[1-9]" "$log"; done
      grep -E '^(RUN |PASS |EXEC PASS)|timer preemptions=' "$log" ;;
  esac
  trap - ERR
  echo "PASS $app ($log)"
done
