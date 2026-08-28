#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later

SCRIPT_DIR="../share/openocd/scripts"

# ADAPTER_DRIVER can set as jlink cmsis-dap ...
ADAPTER_DRIVER=jlink

./openocd -c "bindto 0.0.0.0" -c "telnet port 4444" \
          -c "adapter speed 10000" \
          -c "set CHIP0 1" -c "set C0_DAP 1" -c "set C0_KMH 0" -c "set C0_EHSM 0" \
          -c "set CHIP1 1" -c "set C1_DAP 1" -c "set C1_KMH 0" -c "set C1_EHSM 0" \
          -c "set CONNET_C0_DAP 1" -c -c "set CONNET_C1_DAP 1" \
          -c "set C0_ENCODERS [range 0 39]" \
          -c "set C0_ATBBRIDGES [range 0 39]" \
          -c "set C0_FUNNELS [range 0 9]" \
          -c "set C0_ETRS [range 0 2]" \
          -c "set C1_ENCODERS [range 0 39]" \
          -c "set C1_ATBBRIDGES [range 0 39]" \
          -c "set C1_FUNNELS [range 0 9]" \
          -c "set C1_ETRS [range 0 2]" \
          -c "set C0_ETR0_RAMADDR 0xc0100000000" -c "set C0_ETR0_RAMSIZE 0x40000000" \
          -c "set C0_ETR1_RAMADDR 0xc0200000000" -c "set C0_ETR1_RAMSIZE 0x40000000" \
          -c "set C0_ETR2_RAMADDR 0xc0300000000" -c "set C0_ETR2_RAMSIZE 0x40000000" \
          -c "set C1_ETR0_RAMADDR 0xe0000000000" -c "set C1_ETR0_RAMSIZE 0x40000000" \
          -c "set C1_ETR1_RAMADDR 0xe0100000000" -c "set C1_ETR1_RAMSIZE 0x40000000" \
          -c "set C1_ETR2_RAMADDR 0xe0200000000" -c "set C1_ETR2_RAMSIZE 0x40000000" \
          -c "set RVTRACE 1" \
          -c "set CSTRACE 1" \
          -f %SCRIPT_DIR%\interface\%ADAPTER_DRIVER%.cfg \
          -f scripts\spacemit-v100-trace-dap.cfg
