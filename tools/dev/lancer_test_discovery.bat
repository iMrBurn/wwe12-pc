@echo off
rem Opens the launcher with the FAKE community repository (no network): run tools\dev\depot_discovery_test.ps1 first.
rem MODS > Discovery then reads Documents\wwe12_test\discovery_test (index.json + small test mods of our own).
set WWE12_DISCOVERY_DIR=%USERPROFILE%\Documents\wwe12_test\discovery_test
start "" "%~dp0..\..\port\out\build\win-amd64-release\WWE12 Launcher.exe"
