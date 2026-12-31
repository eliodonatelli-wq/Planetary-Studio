$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force package | Out-Null
$fx = "$env:windir\Microsoft.NET\Framework64\v4.0.30319"
& "$fx\csc.exe" /nologo /target:winexe /platform:x64 /out:package\PlanetaryStudio.exe /r:"$fx\WPF\PresentationFramework.dll" /r:"$fx\WPF\PresentationCore.dll" /r:"$fx\WPF\WindowsBase.dll" /r:System.Xaml.dll windows\Studio.cs windows\Curves.cs windows\Factory.cs windows\Tools.cs windows\Layers.cs windows\Editor.cs windows\Smoke13.cs windows\Workbench.cs windows\CaptureSource.cs windows\Palettes.cs windows\Project.cs windows\Port.cs windows\Bridge.cs windows\Commands.cs /r:System.Web.Extensions.dll /r:System.Windows.Forms.dll
if ($LASTEXITCODE) {throw 'UI'}
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$compiler = "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=x64 && cl /nologo /EHsc /std:c++20 /utf-8 /O2 /MT /D_WIN32_WINNT=0x0A00 /DNOMINMAX /D_USE_MATH_DEFINES /Iinclude /Irelease_rc_build9 /Iwindows\compat"
cmd /c "$compiler /LD windows\engine.cpp src\ser_reader.cpp /Fe:package\Engine.dll /link mfplat.lib mfreadwrite.lib mfuuid.lib /IMPLIB:Engine.lib"
if ($LASTEXITCODE) {throw 'Engine'}
cmd /c "$compiler windows\check.cpp src\ser_reader.cpp /Fe:compare.exe /link mfplat.lib mfreadwrite.lib mfuuid.lib"
if ($LASTEXITCODE) {throw 'Compare'}
.\compare.exe
if ($LASTEXITCODE) {throw 'Filter comparison'}
Copy-Item release_rc_build9\palettes\*, release_rc_build9\SOURCES.md, windows\README.md package
Copy-Item gallery package -Recurse -Force
Copy-Item windows\plugin package -Recurse -Force
Copy-Item windows\manage.py, windows\analyze.py package
Invoke-WebRequest -Uri 'https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip' -OutFile py.zip
if ((Get-FileHash py.zip).Hash -ne '4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3') {throw 'Python digest'}
Expand-Archive py.zip package/runtime
python -m pip install --target package/runtime/analysis --platform win_amd64 --python-version 3.12 --implementation cp --abi cp312 --only-binary=:all: --no-deps --no-compile --require-hashes -r windows/requirements.txt
if ($LASTEXITCODE) {throw 'Analysis dependencies'}
& .\package\runtime\python.exe -I -B windows\package_test.py
if ($LASTEXITCODE) {throw 'Isolated installer checks'}
