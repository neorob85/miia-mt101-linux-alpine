#!/bin/bash
# Runs the capacity code of the patched generic-adc-battery driver on the PC, with the tables of the
# compiled device tree and a simulated battery. Run it after scripts/build-kernel.sh.
set -euo pipefail
R=$(cd "$(dirname "$0")/../.." && pwd); K=$(echo "$R"/work/linux-*[0-9]); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
DTB=$(find "$R/work/kernel-build/arch/arm/boot/dts" -name 'rk3066a-miia-mt101.dtb')
table() { "$R/work/kernel-build/scripts/dtc/dtc" -q -I dtb -O dts "$DTB" | sed -n "s/.*$1 = <\(.*\)>;/\1/p" | tr ' ' '\n' | paste -d, - - | sed 's/.*/{&},/'; }
{
	echo '#include "stubs.h"'
	sed -n '/^#define GAB_POLL_MS/,/^#define GAB_BATTERY_MARGIN/p' "$K/drivers/power/supply/generic-adc-battery.c"
	sed -n '/^int power_supply_ocv2cap_simple/,/^}/p' "$K/drivers/power/supply/power_supply_core.c"
	sed -n '/^static void gab_cap_work/,/^}/p' "$K/drivers/power/supply/generic-adc-battery.c"
	echo 'static struct power_supply_battery_ocv_table dis[] = {'; table ocv-capacity-table-0; echo '};'
	echo 'static struct power_supply_battery_ocv_table chg[] = {'; table charge-capacity-table; echo '};'
	echo '#include "sim.h"'
} > "$T/t.c"
gcc -Wall -Wno-unused -fsanitize=address,undefined -I"$(dirname "$0")" -o "$T/t" "$T/t.c"; "$T/t"
