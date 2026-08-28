REM SPDX-License-Identifier: GPL-2.0-or-later
@echo off
setlocal

set SCRIPT_DIR=..\share\openocd\scripts

REM ADAPTER_DRIVER can set as jlink cmsis-dap ...
set ADAPTER_DRIVER=jlink

openocd -c "bindto 0.0.0.0" -c "gdb port 1024" -c "telnet port 4444" ^
        -c "set SPEED 8000" ^
        -c "set SECJTAG 0" ^
        -c "set TARGET acpu" ^
        -c "set CLUSTERS {0 1 2 3}" ^
        -c "set CLUSTER0_COREIDS {0 1 2 3}" ^
        -c "set CLUSTER1_COREIDS {0 1 2 3}" ^
        -c "set CLUSTER2_COREIDS {0 1 2 3}" ^
        -c "set CLUSTER3_COREIDS {0 1 2 3}" ^
        -c "set RVTRACE 0" ^
        -c "set CSTRACE 0" ^
        -c "set ENCODERS {0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}" ^
        -c "set ATBBRIDGES {0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}" ^
        -c "set FUNNELS {0 1 2 3}" ^
        -f %SCRIPT_DIR%\interface\%ADAPTER_DRIVER%.cfg ^
        -f scripts\spacemit-k3.cfg

endlocal

pause
