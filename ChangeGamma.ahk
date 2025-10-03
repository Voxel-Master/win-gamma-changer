#Requires AutoHotkey v2.0
gammaExe := "M:\cli_tools\gamma\gammactl.exe"

; ^+!, / ^+!- / ^+!.
F13:: Run(Format('{} /c ""{}"" dec', A_ComSpec, gammaExe), , "Hide")
F14:: Run(Format('{} /c ""{}"" inc', A_ComSpec, gammaExe), , "Hide")
F15:: Run(Format('{} /c ""{}"" reset', A_ComSpec, gammaExe), , "Hide")
