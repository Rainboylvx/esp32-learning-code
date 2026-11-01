#!/usr/bin/env bash
# 在主机上编译真实 BSP 源码；测试不需要接板，也不代表硬件已经验收。
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
EXAMPLES="$(cd "$HERE/../.." && pwd)"
TEMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TEMP_DIR"' EXIT
cc -std=c11 -Wall -Wextra -Werror -I"$HERE/stubs" \
  -I"$EXAMPLES/21-rmt-ir-receive/components/BSP/NEC" \
  "$HERE/test_nec.c" "$EXAMPLES/21-rmt-ir-receive/components/BSP/NEC/nec.c" \
  -o "$TEMP_DIR/nec"
"$TEMP_DIR/nec"
cc -std=c11 -Wall -Wextra -Werror -I"$HERE/stubs" \
  -I"$EXAMPLES/15-i2c-eeprom/components/BSP/EEPROM" \
  "$HERE/test_eeprom.c" "$EXAMPLES/15-i2c-eeprom/components/BSP/EEPROM/eeprom.c" \
  -o "$TEMP_DIR/eeprom"
"$TEMP_DIR/eeprom"
# 两课使用的 NEC 编解码器必须保持一致。
cmp "$EXAMPLES/21-rmt-ir-receive/components/BSP/NEC/nec.c" \
    "$EXAMPLES/22-rmt-ir-transmit/components/BSP/NEC/nec.c"
