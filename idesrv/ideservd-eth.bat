@echo off
REM
REM Set the network address of C64 (hex, 00-0F)

SET NET=00

ideservd.exe -N 0x%NET% -m eth

REM
REM Alternatively specify network interface address
REM ideservd.exe -i 192.168.0.2 -N 0x%NET% -m eth
