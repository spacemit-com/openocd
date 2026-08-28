# SPDX-License-Identifier: GPL-2.0-or-later
#!/bin/bash

./openocd_v100_run.sh \
    --adapter-driver jlink \
    --speed 10000 \
    --gdb-port 1024 \
    --telnet-port 4444 \
    --debug-level 2 \
    --log-output default \
    --chip0-targets "{kmh}" \
    --chip1-targets "{kmh}" \
    --chip0-clusters "{10 11 12 13 14 15}" \
    --chip1-clusters "{10 11 12 13 14 15}"
