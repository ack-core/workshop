@echo off
call build_wasm_editor.bat || exit /b 1
xcopy binary_editor bundle_editor\binary_editor /E /I /Y /Q || exit /b 1
xcopy resources bundle_editor\resources /E /I /Y /Q || exit /b 1
xcopy tools bundle_editor\tools /E /I /Y /Q || exit /b 1
if exist game\resources xcopy game\resources bundle_editor\resources /E /I /Y /Q || exit /b 1
python tools\gen_prefabs.py -s bundle_editor\resources\prefabs bundle_editor\resources\ui -d bundle_editor\binary_editor\data\prefabs.bin || exit /b 1
