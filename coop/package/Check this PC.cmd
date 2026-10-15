@echo off
rem Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
pwsh -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Start-Lan.ps1" -Role Join -Check || powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Start-Lan.ps1" -Role Join -Check
pause
