$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force package | Out-Null
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$compiler = "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=x64 && cl /nologo /EHsc /std:c++20 /utf-8 /O2 /MT /D_WIN32_WINNT=0x0A00 /DNOMINMAX /D_USE_MATH_DEFINES /Iinclude /Irelease_rc_build9 /Iwindows\compat"
cmd /c "$compiler /LD windows\engine.cpp src\ser_reader.cpp /Fe:package\Engine.dll /link mfplat.lib mfreadwrite.lib mfuuid.lib /IMPLIB:Engine.lib"
if ($LASTEXITCODE) {throw 'Engine'}
cmd /c "$compiler windows\check.cpp src\ser_reader.cpp /Fe:compare.exe /link mfplat.lib mfreadwrite.lib mfuuid.lib"
if ($LASTEXITCODE) {throw 'Compare'}
.\compare.exe
if ($LASTEXITCODE) {throw 'Filter comparison'}
$fx = "$env:windir\Microsoft.NET\Framework64\v4.0.30319"
& "$fx\csc.exe" /nologo /target:winexe /platform:x64 /out:package\PlanetaryStudio.exe /r:"$fx\WPF\PresentationFramework.dll" /r:"$fx\WPF\PresentationCore.dll" /r:"$fx\WPF\WindowsBase.dll" /r:System.Xaml.dll windows\Studio.cs windows\Curves.cs windows\Factory.cs windows\Tools.cs windows\Layers.cs windows\Editor.cs windows\Smoke13.cs windows\Workbench.cs windows\CaptureSource.cs windows\Palettes.cs
if ($LASTEXITCODE) {throw 'UI'}
Copy-Item release_rc_build9\palettes\*, release_rc_build9\SOURCES.md, windows\README.md, windows\Guida-rapida.txt package
Copy-Item gallery package -Recurse -Force
