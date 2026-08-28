#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# OpenOCD Launcher for Linux (J-Link auto detection)

set -e

# Targets try to connect (rcpu dap ehsm x100 kmh)
C0_TARGETS="{rcpu x100 kmh}"
C1_TARGETS="{rcpu x100 kmh}"

# ACPU clusters try to connect (0-15 for each chip)
C0_CLUSTERS="{0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}"
C1_CLUSTERS="{0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}"

# ACPU X100 clusters cores try to connect (0-3 for each cluster)
C0_CLUSTER0_COREIDS="{0 1 2 3}"
C0_CLUSTER1_COREIDS="{0 1 2 3}"
C0_CLUSTER2_COREIDS="{0 1 2 3}"
C0_CLUSTER3_COREIDS="{0 1 2 3}"
C0_CLUSTER4_COREIDS="{0 1 2 3}"
C0_CLUSTER5_COREIDS="{0 1 2 3}"
C0_CLUSTER6_COREIDS="{0 1 2 3}"
C0_CLUSTER7_COREIDS="{0 1 2 3}"
C0_CLUSTER8_COREIDS="{0 1 2 3}"
C0_CLUSTER9_COREIDS="{0 1 2 3}"
C1_CLUSTER0_COREIDS="{0 1 2 3}"
C1_CLUSTER1_COREIDS="{0 1 2 3}"
C1_CLUSTER2_COREIDS="{0 1 2 3}"
C1_CLUSTER3_COREIDS="{0 1 2 3}"
C1_CLUSTER4_COREIDS="{0 1 2 3}"
C1_CLUSTER5_COREIDS="{0 1 2 3}"
C1_CLUSTER6_COREIDS="{0 1 2 3}"
C1_CLUSTER7_COREIDS="{0 1 2 3}"
C1_CLUSTER8_COREIDS="{0 1 2 3}"
C1_CLUSTER9_COREIDS="{0 1 2 3}"

GDB_PORT=1024
TELNET_PORT=4444
DEBUG_LEVEL=2
LOG_OUTPUT=default
ADAPTER_DRIVER=jlink
ADAPTER_SPEED=10000
ADAPTER_COUNT=0
SERIAL_LIST=""
SELECTED_ADAPTER=""
SELECTED_SERIAL=""
INTERACTIVE=1
SCAN_ONLY=0

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "$SCRIPT_DIR")"
OPENOCD_BIN="$ROOT_DIR/bin/openocd"
INTERFACE_CFG=
TARGET_CFG="$SCRIPT_DIR/scripts/spacemit-v100.cfg"

echo "========================================"
echo "OpenOCD Launcher"
echo "========================================"
echo ""

# ============ Functions ============

print_help() {
    echo "openocd_v100_run.sh"
    echo "  script for launching OpenOCD on Linux"
    echo ""
    echo "Options:"
    echo "  [--help]                            prints this help"
    echo "  [--scan-only]                       show command without running"
    echo "  [--disable-interactive-mode]        disable interactive selection"
    echo "  [--adapter-driver DRIVER]           set adapter driver"
    echo "  [--adapter-serial SERIAL]           specify adapter serial number"
    echo "  [--speed KHZ]                       set adapter speed in kHz"
    echo "  [--gdb-port PORT]                   set gdb server port"
    echo "  [--telnet-port PORT]                set telnet server port"
    echo "  [--debug-level LEVEL]               set debug level (0=ERROR 1=WARNING 2=INFO 3=DEBUG)"
    echo "  [--log-output FILENAME]             redirect log output to file"
    echo "  [--chip0-targets TARGETS]           set chip0 targets try to connect (rcpu dap ehsm x100 kmh)"
    echo "  [--chip1-targets TARGETS]           set chip1 targets try to connect (rcpu dap ehsm x100 kmh)"
    echo "  [--chip0-clusters CLUSTERS]         set chip0 acpu clusters try to connect (0-15)"
    echo "  [--chip1-clusters CLUSTERS]         set chip1 acpu clusters try to connect (0-15)"
    echo "  [--chip0-cluster0-coreids COREIDS]  set chip0 cluster0 coreids try to connect (0-3)"
    echo "  [--chip1-cluster0-coreids COREIDS]  set chip1 cluster0 coreids try to connect (0-3)"
    echo ""
    echo "Examples:"
    echo "  openocd_v100_run.sh"
    echo "  openocd_v100_run.sh --scan-only"
    echo "  openocd_v100_run.sh --adapter-driver ftdi"
    echo "  openocd_v100_run.sh --adapter-serial 123456"
    echo "  openocd_v100_run.sh --chip0-targets \"{rcpu}\""
    echo "  openocd_v100_run.sh --chip1-targets \"{x100 kmh}\""
    echo "  openocd_v100_run.sh --chip0-clusters \"{0 1}\""
    echo "  openocd_v100_run.sh --chip1-clusters \"{4 5 6 7}\""
    echo "  openocd_v100_run.sh --chip0-cluster0-coreids \"{0 1}\""
    echo "  openocd_v100_run.sh --chip1-cluster0-coreids \"{2 3}\""
}

detect_and_select_adapter() {
    echo "Detecting J-Link adapters..."
    echo ""

    ADAPTER_COUNT=0
    SERIAL_LIST=""

    while IFS= read -r serial; do
        ((++ADAPTER_COUNT))
        SERIAL_LIST="$SERIAL_LIST $serial"
        echo "[$ADAPTER_COUNT]  $ADAPTER_DRIVER serial: $serial"
    done < <("$OPENOCD_BIN" -c "adapter driver $ADAPTER_DRIVER" 2>&1 | grep "serial:" | awk '{print $NF}')

    echo ""

    if [ "$ADAPTER_COUNT" -eq 0 ]; then
        echo "Single or no adapter detected, no serial needed"
        SELECTED_SERIAL=""
        return
    fi

    if [ "$INTERACTIVE" -eq 1 ]; then
        echo "Available adapters:"
        local idx=0
        for serial in $SERIAL_LIST; do
            ((++idx))
            echo "  $idx - $serial"
        done
        echo ""
        read -p "Select adapter (1-$ADAPTER_COUNT, default 1): " SELECTED_ADAPTER
        SELECTED_ADAPTER=${SELECTED_ADAPTER:-1}
    else
        echo "ERROR: Multiple adapters found but interactive mode disabled"
        echo ""
        exit 1
    fi

    local idx=0
    for serial in $SERIAL_LIST; do
        ((++idx))
        if [ "$idx" -eq "$SELECTED_ADAPTER" ]; then
            SELECTED_SERIAL="$serial"
        fi
    done

    echo ""
    echo "Selected adapter serial: $SELECTED_SERIAL"
    echo ""
}

match_tap_type() {
    local idcode="$1"
    local is_kmh=0

    if [ "${idcode^^}" == "${IDCODE_X100^^}" ]; then
        ((++X100_RCPU_COUNT))
        local chip_index=$((($X100_RCPU_COUNT - 1) / 2))
        eval "CHIP$chip_index=1"
    elif [ "${idcode^^}" == "${IDCODE_EHSM^^}" ]; then
        local chip_index=$((($X100_RCPU_COUNT - 1) / 2))
        eval "C${chip_index}_EHSM=1"
    elif [ "${idcode^^}" == "${IDCODE_DAP^^}" ]; then
        local chip_index=$((($X100_RCPU_COUNT - 1) / 2))
        eval "C${chip_index}_DAP=1"
    else
        if [ "${idcode^^}" == "${IDCODE_KMH15^^}" ] || \
           [ "${idcode^^}" == "${IDCODE_KMH14^^}" ] || \
           [ "${idcode^^}" == "${IDCODE_KMH13^^}" ] || \
           [ "${idcode^^}" == "${IDCODE_KMH12^^}" ] || \
           [ "${idcode^^}" == "${IDCODE_KMH11^^}" ] || \
           [ "${idcode^^}" == "${IDCODE_KMH10^^}" ]; then
            is_kmh=1
        fi

        if [ "$is_kmh" -eq 1 ]; then
            local chip_index=$(($X100_RCPU_COUNT / 2))
            eval "C${chip_index}_KMH=1"
        else
            echo "   - Unknown IDCODE: $idcode"
            exit 1
        fi
    fi
}

# ============ Parse Command Line Arguments ============
while [[ $# -gt 0 ]]; do
    case "$1" in
        --help)
            print_help
            exit 0
            ;;
        --scan-only)
            SCAN_ONLY=1
            shift
            ;;
        --disable-interactive-mode)
            INTERACTIVE=0
            shift
            ;;
        --adapter-driver)
            ADAPTER_DRIVER="$2"
            shift 2
            ;;
        --adapter-serial)
            SELECTED_SERIAL="$2"
            shift 2
            ;;
        --speed)
            ADAPTER_SPEED="$2"
            shift 2
            ;;
        --gdb-port)
            GDB_PORT="$2"
            shift 2
            ;;
        --telnet-port)
            TELNET_PORT="$2"
            shift 2
            ;;
        --debug-level)
            DEBUG_LEVEL="$2"
            shift 2
            ;;
        --log-output)
            LOG_OUTPUT="$2"
            shift 2
            ;;
        --chip0-targets)
            C0_TARGETS="${2//\"/}"
            shift 2
            ;;
        --chip1-targets)
            C1_TARGETS="${2//\"/}"
            shift 2
            ;;
        --chip0-clusters)
            C0_CLUSTERS="${2//\"/}"
            shift 2
            ;;
        --chip1-clusters)
            C1_CLUSTERS="${2//\"/}"
            shift 2
            ;;
        --chip0-cluster*-coreids)
            cluster_num=$(echo "$1" | sed 's/--chip0-cluster\([0-9]*\)-coreids/\1/')
            var_name="C0_CLUSTER${cluster_num}_COREIDS"
            eval "$var_name=\"${2//\"/}\""
            shift 2
            ;;
        --chip1-cluster*-coreids)
            cluster_num=$(echo "$1" | sed 's/--chip1-cluster\([0-9]*\)-coreids/\1/')
            var_name="C1_CLUSTER${cluster_num}_COREIDS"
            eval "$var_name=\"${2//\"/}\""
            shift 2
            ;;
        *)
            shift
            ;;
    esac
done

# ============ Check OpenOCD ============
if [ ! -f "$OPENOCD_BIN" ]; then
    echo "ERROR: OpenOCD not found at $OPENOCD_BIN"
    echo ""
    exit 1
fi

# ============ Check Configs ============
if [ "$ADAPTER_DRIVER" = "jlink" ]; then
    INTERFACE_CFG="${ROOT_DIR}/share/openocd/scripts/interface/jlink.cfg"
elif [ "$ADAPTER_DRIVER" = "ftdi" ]; then
    INTERFACE_CFG="${ROOT_DIR}/share/openocd/scripts/interface/ftdi/v100.cfg"
else
    echo "ERROR: Unknown adapter driver: $ADAPTER_DRIVER"
    echo ""
    exit 1
fi

if [ ! -f "$INTERFACE_CFG" ]; then
    echo "ERROR: Interface config not found at $INTERFACE_CFG"
    echo ""
    exit 1
fi

if [ ! -f "$TARGET_CFG" ]; then
    echo "ERROR: Target config not found at $TARGET_CFG"
    echo ""
    exit 1
fi

# ============ Set basic openocd command ============
OPENOCD_CMD=(
    "$OPENOCD_BIN"
    -c "bindto 0.0.0.0"
    -c "gdb port $GDB_PORT"
    -c "telnet port $TELNET_PORT"
    -c "adapter speed $ADAPTER_SPEED"
    -f "$INTERFACE_CFG"
)

# ============ Select J-Link adapters ============
if [ -z "$SELECTED_SERIAL" ]; then
    detect_and_select_adapter
fi

if [ -n "$SELECTED_SERIAL" ]; then
    OPENOCD_CMD+=(-c "adapter serial $SELECTED_SERIAL")
fi

# ============ Detect TAP count ============
echo "Detecting TAPs..."
echo ""

# TAP IDCODE mapping
IDCODE_RCPU="0x10000E21"
IDCODE_EHSM="0x12050A6D"
IDCODE_DAP="0x4BA06477"
IDCODE_X100="0x10000E21"
IDCODE_KMH15="0x0000F001"
IDCODE_KMH14="0x0000E001"
IDCODE_KMH13="0x0000D001"
IDCODE_KMH12="0x0000C001"
IDCODE_KMH11="0x0000B001"
IDCODE_KMH10="0x0000A001"

X100_RCPU_COUNT=0
CHIP0=0
CHIP1=0
C0_KMH=0
C1_KMH=0
C0_DAP=0
C1_DAP=0
C0_EHSM=0
C1_EHSM=0

IDCODE_LIST=""
while IFS= read -r line; do
    if [[ $line =~ IDCODE:\ (0x[0-9A-Fa-f]+) ]]; then
        idcode="${BASH_REMATCH[1]}"
        IDCODE_LIST="$IDCODE_LIST $idcode"
    fi
done < <("${OPENOCD_CMD[@]}" -c "transport select jtag" -c "jtag init" -c "init" -c "set idcode_list {}; foreach tap [jtag names] { set idcode [jtag cget \$tap -idcode]; lappend idcode_list \"0x[format %08x \$idcode]\" }; foreach idcode \$idcode_list { echo \"IDCODE: \$idcode\" }" -c "shutdown" 2>&1)

for idcode in $IDCODE_LIST; do
    echo " - IDCODE: $idcode"
    match_tap_type "$idcode"
done

echo ""
echo "Detected TAPs"
echo ""

# ============ Build OpenOCD command ============
OPENOCD_CMD+=(-c "set CHIP0 $CHIP0" -c "set C0_KMH $C0_KMH" -c "set C0_DAP $C0_DAP" -c "set C0_EHSM $C0_EHSM")
OPENOCD_CMD+=(-c "set CHIP1 $CHIP1" -c "set C1_KMH $C1_KMH" -c "set C1_DAP $C1_DAP" -c "set C1_EHSM $C1_EHSM")
OPENOCD_CMD+=(-c "set C0_TARGETS $C0_TARGETS" -c "set C1_TARGETS $C1_TARGETS")
OPENOCD_CMD+=(-c "set C0_CLUSTERS $C0_CLUSTERS" -c "set C1_CLUSTERS $C1_CLUSTERS")

for i in {0..9}; do
    var_c0="C0_CLUSTER${i}_COREIDS"
    var_c1="C1_CLUSTER${i}_COREIDS"
    OPENOCD_CMD+=(-c "set C0_CLUSTER${i}_COREIDS ${!var_c0}" -c "set C1_CLUSTER${i}_COREIDS ${!var_c1}")
done

OPENOCD_CMD+=(-f "$TARGET_CFG" -d$DEBUG_LEVEL -l $LOG_OUTPUT)

echo "========================================"
echo "OpenOCD command:"
echo "========================================"
echo "${OPENOCD_CMD[@]}"
echo ""

if [ "$SCAN_ONLY" == "1" ]; then
    echo "Scan-only mode requested"
    echo ""
    exit 0
fi

# ============ Run OpenOCD ============
echo "Starting OpenOCD..."
echo ""

"${OPENOCD_CMD[@]}"
EXIT_CODE=$?

echo ""
echo "OpenOCD exited with code $EXIT_CODE"
echo ""

exit $EXIT_CODE
