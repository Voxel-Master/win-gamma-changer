# win-gamma-changer

Grants the ability to change your gamma values programmatically (such as with keyboard macros), instead of just manually with dccw or similar tools.

# How to use

I don't usually develop with C and only set this up once, so bear with me if the following guide is incomplete.

### Set up C compiling

Note: you just need to compile the C file. If you already know how do that, skip this section and just compile it.

* Install "Build Tools for Visual Studio"
* Open "x64 Native Tools Command Prompt for VS 2022"
* Navigate to project root
* Run `cl gammactl.c /W3 /O2 /link user32.lib gdi32.lib`
* Put `gammactl.exe` on your PATH. That way you can use it in the terminal anywhere by typing `gammactl`, instead of having to provide the entire path like `C:\cli_tools\gamma\gammactl.exe` every time.

### Use from terminal

At this point, you can already change your gamma from the terminal by executing `gammactl` with options "inc", "dec", "set <val>", "reset" or "get". Executing it with no options shows a small help menu. Remember that you have to reopen terminals after changing environment variables (like PATH), for them to pull any changes to env variables.

### Set up autohotkey script

You'll obviously need to install Autohotkey first, but Google should help with that.

* Update the `gammaExe` variable in the Autohotkey-Script (`.ahk`) to match your install location.
* If desired, change the hotkeys used in the Autohotkey-Script to whatever you desire. Default is F13/F14/F15, and there is commented out code for CTRL+ALT+comma/dot/minus (equivalent keys on a English keyboard would be comma/dot/backslash I think)
* Run the Autohotkey-Script

# Limitations

I wrote this script for my own use, which means it fits exactly my usecase and isn't necessarily very generalized.

For example, it only changes gamma on the main monitor, which is what I needed.

It's also obviously not very easy-to-use for non-programmers, but I hope the provided guide should help with that. Please ask a search engine or AI tool of your choice if something doesn't work, before creating an issue (but feel free to propose updates to the code or README if it makes sense).

The script was also only developed and tested for Windows 10 so far. I would assume it works just as well in Windows 11, or perhaps Windows 7 and older versions, but neither of those were tested.

# Disclaimer

This tool was written with help from ChatGPT. My own programming skills are more along the lines of Python and Java and I don't usually develop with C, thus the C code is more or less straight from ChatGPT, and probably looks like *** to anybody who knows what they're doing. Feel free to contribute if it bothers you.