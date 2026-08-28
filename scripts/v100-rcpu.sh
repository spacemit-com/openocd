# SPDX-License-Identifier: GPL-2.0-or-later
#!/bin/bash

./openocd_v100_run.sh \
    --adapter-driver jlink \
    --speed 10000 \
    --gdb-port 1024 \
    --telnet-port 4444 \
    --debug-level 2 \
    --log-output default \
    --chip0-targets "{rcpu}" \
    --chip1-targets "{rcpu}"
