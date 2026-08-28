# SPDX-License-Identifier: GPL-2.0-or-later
#!/bin/bash

./openocd_v100_run.sh \
    --adapter-driver jlink \
    --speed 10000 \
    --gdb-port 1024 \
    --telnet-port 4444 \
    --debug-level 2 \
    --log-output default \
    --chip0-targets "{x100}" \
    --chip1-targets "{x100}" \
    --chip0-clusters "{0 1 2 3 4 5 6 7 8 9}" \
    --chip1-clusters "{0 1 2 3 4 5 6 7 8 9}" \
    --chip0-cluster0-coreids "{0 1 2 3}" \
    --chip0-cluster1-coreids "{0 1 2 3}" \
    --chip0-cluster2-coreids "{0 1 2 3}" \
    --chip0-cluster3-coreids "{0 1 2 3}" \
    --chip0-cluster4-coreids "{0 1 2 3}" \
    --chip0-cluster5-coreids "{0 1 2 3}" \
    --chip0-cluster6-coreids "{0 1 2 3}" \
    --chip0-cluster7-coreids "{0 1 2 3}" \
    --chip0-cluster8-coreids "{0 1 2 3}" \
    --chip0-cluster9-coreids "{0 1 2 3}" \
    --chip1-cluster0-coreids "{0 1 2 3}" \
    --chip1-cluster1-coreids "{0 1 2 3}" \
    --chip1-cluster2-coreids "{0 1 2 3}" \
    --chip1-cluster3-coreids "{0 1 2 3}" \
    --chip1-cluster4-coreids "{0 1 2 3}" \
    --chip1-cluster5-coreids "{0 1 2 3}" \
    --chip1-cluster6-coreids "{0 1 2 3}" \
    --chip1-cluster7-coreids "{0 1 2 3}" \
    --chip1-cluster8-coreids "{0 1 2 3}" \
    --chip1-cluster9-coreids "{0 1 2 3}"
