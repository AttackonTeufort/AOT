@echo off
setlocal

if not exist "output" mkdir output
for %%i in (popfiles\*.pop) do (
	echo "Found popfile: %%~ni"
	for /f "tokens=*" %%f in (maps.txt) do (
		echo "Generating %%f_%%~ni for %%f"
		copy /y "%%i" "output\%%f_%%~ni.pop"
	)
	for /f "tokens=*" %%f in (event_maps.txt) do (
		echo "Generating %%f_%%~ni for %%f"
		copy /y "%%i" "output\%%f_%%~ni.pop"
	)
)