@echo off
REM SPDX-License-Identifier: GPL-2.0-or-later
REM OpenOCD Launcher for Windows CMD (J-Link auto detection)

setlocal EnableDelayedExpansion

echo ========================================
echo OpenOCD Launcher
echo ========================================
echo.

REM Targets try to connect (rcpu dap ehsm x100 kmh)
set C0_TARGETS={rcpu x100 kmh}
set C1_TARGETS={rcpu x100 kmh}

REM ACPU clusters try to connect (0-15 for each chip)
set C0_CLUSTERS={0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}
set C1_CLUSTERS={0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}

REM ACPU X100 clusters cores try to connect (0-3 for each cluster)
set C0_CLUSTER0_COREIDS={0 1 2 3}
set C0_CLUSTER1_COREIDS={0 1 2 3}
set C0_CLUSTER2_COREIDS={0 1 2 3}
set C0_CLUSTER3_COREIDS={0 1 2 3}
set C0_CLUSTER4_COREIDS={0 1 2 3}
set C0_CLUSTER5_COREIDS={0 1 2 3}
set C0_CLUSTER6_COREIDS={0 1 2 3}
set C0_CLUSTER7_COREIDS={0 1 2 3}
set C0_CLUSTER8_COREIDS={0 1 2 3}
set C0_CLUSTER9_COREIDS={0 1 2 3}
set C1_CLUSTER0_COREIDS={0 1 2 3}
set C1_CLUSTER1_COREIDS={0 1 2 3}
set C1_CLUSTER2_COREIDS={0 1 2 3}
set C1_CLUSTER3_COREIDS={0 1 2 3}
set C1_CLUSTER4_COREIDS={0 1 2 3}
set C1_CLUSTER5_COREIDS={0 1 2 3}
set C1_CLUSTER6_COREIDS={0 1 2 3}
set C1_CLUSTER7_COREIDS={0 1 2 3}
set C1_CLUSTER8_COREIDS={0 1 2 3}
set C1_CLUSTER9_COREIDS={0 1 2 3}

set GDB_PORT=1024
set TELNET_PORT=4444
set DEBUG_LEVEL=2
set LOG_OUTPUT=default
set ADAPTER_DRIVER=jlink
set ADAPTER_SPEED=10000
set ADAPTER_COUNT=0
set SERIAL_LIST=
set SELECTED_ADAPTER=
set SELECTED_SERIAL=
set INTERACTIVE=1
set SCAN_ONLY=0

set SCRIPT_DIR=%~dp0
set ROOT_DIR=%SCRIPT_DIR%..
set OPENOCD_BIN=%ROOT_DIR%\bin\openocd.exe
set INTERFACE_CFG=
set TARGET_CFG=%SCRIPT_DIR%\scripts\spacemit-v100.cfg

REM ============ Parse Command Line Arguments ============
:parse_args
if "%1"=="" goto args_done
if "%1"=="--help" (
    call :print_help
    exit /b 0
)
if "%1"=="--scan-only" (
    set SCAN_ONLY=1
    shift
    goto parse_args
)
if "%1"=="--disable-interactive-mode" (
    set INTERACTIVE=0
    shift
    goto parse_args
)
if "%1"=="--adapter-driver" (
    set ADAPTER_DRIVER=%2
    shift
    shift
    goto parse_args
)
if "%1"=="--adapter-serial" (
    set SELECTED_SERIAL=%2
    shift
    goto parse_args
)
if "%1"=="--speed" (
    set ADAPTER_SPEED=%2
    shift
    shift
    goto parse_args
)
if "%1"=="--gdb-port" (
    set GDB_PORT=%2
    shift
    shift
    goto parse_args
)
if "%1"=="--telnet-port" (
    set TELNET_PORT=%2
    shift
    shift
    goto parse_args
)
if "%1"=="--debug-level" (
    set DEBUG_LEVEL=%2
    shift
    shift
    goto parse_args
)
if "%1"=="--log-output" (
    set LOG_OUTPUT=%2
    shift
    shift
    goto parse_args
)
if "%1"=="--chip0-targets" (
    set C0_TARGETS=%2
    set C0_TARGETS=!C0_TARGETS:"=!
    shift
    shift
    goto parse_args
)
if "%1"=="--chip1-targets" (
    set C1_TARGETS=%2
    set C1_TARGETS=!C1_TARGETS:"=!
    shift
    shift
    goto parse_args
)
if "%1"=="--chip0-clusters" (
    set C0_CLUSTERS=%2
    set C0_CLUSTERS=!C0_CLUSTERS:"=!
    shift
    shift
    goto parse_args
)
if "%1"=="--chip1-clusters" (
    set C1_CLUSTERS=%2
    set C1_CLUSTERS=!C1_CLUSTERS:"=!
    shift
    shift
    goto parse_args
)
for /L %%i in (0,1,9) do (
    if "%1"=="--chip0-cluster%%i-coreids" (
        set "C0_CLUSTER%%i_COREIDS=%2"
        set "C0_CLUSTER%%i_COREIDS=!C0_CLUSTER%%i_COREIDS:"=!"
        shift
        shift
        goto parse_args
    )

    if "%1"=="--chip1-cluster%%i-coreids" (
        set "C1_CLUSTER%%i_COREIDS=%2"
        set "C1_CLUSTER%%i_COREIDS=!C1_CLUSTER%%i_COREIDS:"=!"
        shift
        shift
        goto parse_args
    )
)
shift
goto parse_args

:args_done

REM ============ Check OpenOCD ============
if not exist "%OPENOCD_BIN%" (
    echo ERROR: OpenOCD not found at %OPENOCD_BIN%
    echo.
    pause
    exit /b 1
)

REM ============ Check Configs ============
if "%ADAPTER_DRIVER%"=="jlink" (
    set INTERFACE_CFG=%ROOT_DIR%\share\openocd\scripts\interface\jlink.cfg
) else if "%ADAPTER_DRIVER%"=="ftdi" (
    set INTERFACE_CFG=%ROOT_DIR%\share\openocd\scripts\interface\ftdi\v100.cfg
) else (
    echo ERROR: Unknown adapter driver: %ADAPTER_DRIVER%
    echo.
    pause
    exit /b 1
)

if not exist "%INTERFACE_CFG%" (
    echo ERROR: Interface config not found
    echo.
    pause
    exit /b 1
)

if not exist "%TARGET_CFG%" (
    echo ERROR: Target config not found
    echo.
    pause
    exit /b 1
)

REM ============ Set basic openocd command ============
set OPENOCD_CMD=%OPENOCD_BIN% -c "bindto 0.0.0.0" -c "gdb port %GDB_PORT%" -c "telnet port %TELNET_PORT%" -c "adapter speed %ADAPTER_SPEED%" -f %INTERFACE_CFG%

REM ============ Select J-Link adapters ============
if "%SELECTED_SERIAL%"=="" (
    call :detect_and_select_adapter
)

if not "%SELECTED_SERIAL%"=="" (
    set OPENOCD_CMD=!OPENOCD_CMD! -c "adapter serial %SELECTED_SERIAL%"
)

REM ============ Detect TAP count ============
echo Detecting TAPs...
echo.

REM TAP IDCODE mapping
set IDCODE_RCPU=0x10000E21
set IDCODE_EHSM=0x12050A6D
set IDCODE_DAP=0x4BA06477
set IDCODE_X100=0x10000E21
set IDCODE_KMH15=0x0000F001
set IDCODE_KMH14=0x0000E001
set IDCODE_KMH13=0x0000D001
set IDCODE_KMH12=0x0000C001
set IDCODE_KMH11=0x0000B001
set IDCODE_KMH10=0x0000A001

set X100_RCPU_COUNT=0
set CHIP0=0
set CHIP1=0
set C0_KMH=0
set C1_KMH=0
set C0_DAP=0
set C1_DAP=0
set C0_EHSM=0
set C1_EHSM=0

set IDCODE_LIST=
for /f "tokens=2" %%I in ('^
    %OPENOCD_CMD% ^
    -c "transport select jtag" ^
    -c "jtag init" ^
    -c "init" ^
    -c "set idcode_list {}; foreach tap [jtag names] { set idcode [jtag cget $tap -idcode]; lappend idcode_list \"0x[format %%08x $idcode]\" }; foreach idcode $idcode_list { echo \"IDCODE: $idcode\" }" ^
    -c "shutdown" 2^>^&1 ^| findstr "IDCODE:"^
') do (
    set IDCODE_LIST=!IDCODE_LIST! %%I
)

for %%I in (!IDCODE_LIST!) do (
      echo  - IDCODE: %%I
      call :match_tap_type %%I
)

echo.
echo Detected TAPs
echo.

REM ============ Build OpenOCD command ============
set OPENOCD_CMD=%OPENOCD_CMD% ^
    -c "set CHIP0 %CHIP0%" -c "set C0_KMH %C0_KMH%" -c "set C0_DAP %C0_DAP%" -c "set C0_EHSM %C0_EHSM%" ^
    -c "set CHIP1 %CHIP1%" -c "set C1_KMH %C1_KMH%" -c "set C1_DAP %C1_DAP%" -c "set C1_EHSM %C1_EHSM%" ^
    -c "set C0_TARGETS %C0_TARGETS%" -c "set C1_TARGETS %C1_TARGETS%" ^
    -c "set C0_CLUSTERS %C0_CLUSTERS%" -c "set C1_CLUSTERS %C1_CLUSTERS%" ^
    -c "set C0_CLUSTER0_COREIDS %C0_CLUSTER0_COREIDS%" -c "set C0_CLUSTER1_COREIDS %C0_CLUSTER1_COREIDS%" ^
    -c "set C0_CLUSTER2_COREIDS %C0_CLUSTER2_COREIDS%" -c "set C0_CLUSTER3_COREIDS %C0_CLUSTER3_COREIDS%" ^
    -c "set C0_CLUSTER4_COREIDS %C0_CLUSTER4_COREIDS%" -c "set C0_CLUSTER5_COREIDS %C0_CLUSTER5_COREIDS%" ^
    -c "set C0_CLUSTER6_COREIDS %C0_CLUSTER6_COREIDS%" -c "set C0_CLUSTER7_COREIDS %C0_CLUSTER7_COREIDS%" ^
    -c "set C0_CLUSTER8_COREIDS %C0_CLUSTER8_COREIDS%" -c "set C0_CLUSTER9_COREIDS %C0_CLUSTER9_COREIDS%" ^
    -c "set C1_CLUSTER0_COREIDS %C1_CLUSTER0_COREIDS%" -c "set C1_CLUSTER1_COREIDS %C1_CLUSTER1_COREIDS%" ^
    -c "set C1_CLUSTER2_COREIDS %C1_CLUSTER0_COREIDS%" -c "set C1_CLUSTER3_COREIDS %C1_CLUSTER3_COREIDS%" ^
    -c "set C1_CLUSTER4_COREIDS %C1_CLUSTER4_COREIDS%" -c "set C1_CLUSTER5_COREIDS %C1_CLUSTER5_COREIDS%" ^
    -c "set C1_CLUSTER6_COREIDS %C1_CLUSTER6_COREIDS%" -c "set C1_CLUSTER7_COREIDS %C1_CLUSTER7_COREIDS%" ^
    -c "set C1_CLUSTER8_COREIDS %C1_CLUSTER8_COREIDS%" -c "set C1_CLUSTER9_COREIDS %C1_CLUSTER9_COREIDS%" ^
    -f %TARGET_CFG% -d%DEBUG_LEVEL% -l %LOG_OUTPUT%

echo ========================================
echo OpenOCD command:
echo ========================================
echo !OPENOCD_CMD!
echo.

if "!SCAN_ONLY!"=="1" (
    echo Scan-only mode requested
    echo.
    pause
    exit /b 0
)

REM ============ Run OpenOCD ============
echo Starting OpenOCD...
echo.

%OPENOCD_CMD%

echo.
echo OpenOCD exited with code !ERRORLEVEL!
echo.
pause

endlocal
exit /b !ERRORLEVEL!

REM ============ Functions ============

:print_help
echo openocd_v100_run.bat
echo   script for launching OpenOCD on Windows
echo.
echo Options:
echo   [--help]                            prints this help
echo   [--scan-only]                       show command without running
echo   [--disable-interactive-mode]        disable interactive selection
echo   [--adapter-driver DRIVER]           set adapter driver
echo   [--adapter-serial SERIAL]           specify adapter serial number
echo   [--speed KHZ]                       set adapter speed in kHz
echo   [--gdb-port PORT]                   set gdb server port
echo   [--telnet-port PORT]                set telnet server port
echo   [--debug-level LEVEL]               set debug level (0=ERROR 1=WARNING 2=INFO 3=DEBUG)
echo   [--log-output FILENAME]             redirect log output to file
echo   [--chip0-targets TARGETS]           set chip0 targets try to connect (rcpu dap ehsm x100 kmh)
echo   [--chip1-targets TARGETS]           set chip1 targets try to connect (rcpu dap ehsm x100 kmh)
echo   [--chip0-clusters CLUSTERS]         set chip0 acpu clusters try to connect (0-15)
echo   [--chip1-clusters CLUSTERS]         set chip1 acpu clusters try to connect (0-15)
echo   [--chip0-cluster0-coreids COREIDS]  set chip0 cluster0 coreids try to connect (0-3)
echo   [--chip1-cluster0-coreids COREIDS]  set chip1 cluster0 coreids try to connect (0-3)
echo.
echo Examples:
echo   openocd_v100_run.bat
echo   openocd_v100_run.bat --scan-only
echo   openocd_v100_run.bat --adapter-driver ftdi
echo   openocd_v100_run.bat --adapter-serial 123456
echo   openocd_v100_run.bat --chip0-targets "{rcpu}"
echo   openocd_v100_run.bat --chip1-targets "{x100 kmh}"
echo   openocd_v100_run.bat --chip0-clusters "{0 1}"
echo   openocd_v100_run.bat --chip1-clusters "{4 5 6 7}"
echo   openocd_v100_run.bat --chip0-cluster0-coreids "{0 1}"
echo   openocd_v100_run.bat --chip1-cluster0-coreids "{2 3}"

exit /b 0

:detect_and_select_adapter
echo Detecting and selecting adapters...
echo.

set ADAPTER_COUNT=0
set SERIAL_LIST=

for /f "tokens=6" %%S in ('^
    %OPENOCD_BIN% -c "adapter driver %ADAPTER_DRIVER%" 2^>^&1 ^| findstr "serial:"^
') do (
    set /a ADAPTER_COUNT+=1
    set SERIAL_LIST=!SERIAL_LIST! %%S
    echo [!ADAPTER_COUNT!] %ADAPTER_DRIVER% serial: %%S
)

echo.

if "!ADAPTER_COUNT!"=="0" (
    echo Single or no adapter detected, no serial needed
    set SELECTED_SERIAL=
    exit /b
) else (
    if "!INTERACTIVE!"=="1" (
        echo Available adapters:
        set IDX=0
        for %%S in (!SERIAL_LIST!) do (
            set /a IDX+=1
            echo   !IDX! - %%S
        )
        echo.
        set /p SELECTED_ADAPTER="Select adapter (1-!ADAPTER_COUNT!, default 1): "
        if "!SELECTED_ADAPTER!"=="" set SELECTED_ADAPTER=1
    ) else (
        echo ERROR: Multiple adapters found but interactive mode disabled
        echo.
        pause
        exit /b 1
    )

    set IDX=0
    for %%S in (!SERIAL_LIST!) do (
        set /a IDX+=1
        if "!IDX!"=="!SELECTED_ADAPTER!" (
            set SELECTED_SERIAL=%%S
        )
    )

    echo.
    echo Selected adapter serial: !SELECTED_SERIAL!
)

echo.

exit /b

:match_tap_type
set IDCODE=%1
set IS_KMH=0
if /i "!IDCODE!"=="!IDCODE_X100!" (
    set /a X100_RCPU_COUNT+=1
    set /a CHIP_INDEX=X100_RCPU_COUNT-1
    set /a CHIP_INDEX=CHIP_INDEX/2
    call set CHIP!CHIP_INDEX!=1
) else if /i "!IDCODE!"=="!IDCODE_EHSM!" (
    call set C!CHIP_INDEX!_EHSM=1
) else if /i "!IDCODE!"=="!IDCODE_DAP!" (
    call set C!CHIP_INDEX!_DAP=1
) else (
    if /i "!IDCODE!"=="!IDCODE_KMH15!" set IS_KMH=1
    if /i "!IDCODE!"=="!IDCODE_KMH14!" set IS_KMH=1
    if /i "!IDCODE!"=="!IDCODE_KMH13!" set IS_KMH=1
    if /i "!IDCODE!"=="!IDCODE_KMH12!" set IS_KMH=1
    if /i "!IDCODE!"=="!IDCODE_KMH11!" set IS_KMH=1
    if /i "!IDCODE!"=="!IDCODE_KMH10!" set IS_KMH=1

    if !IS_KMH! equ 1 (
        set /a CHIP_INDEX=X100_RCPU_COUNT/2
        call set C!CHIP_INDEX!_KMH=1
    ) else (
        echo    - Unknown IDCODE: !IDCODE!
        pause
        exit /b 1
    )
)
exit /b
