# Building from source

No game files are in this repository or in the release. The build turns your own JAR files into C++ and compiles them for Windows.

## You need

- Your own copies of the 15 games as `.jar` files in one folder. File names don't matter; `import-catalog.json` lists the supported versions by SHA-256.
- Python 3, MinGW-w64 g++ (C++20), zlib, and the SDL3 MinGW development package.
- Windows with .NET Framework 4.8 (its built-in `csc.exe` compiles the launcher).

## Build

```
python build.py --jars C:\path\to\jars --sdl C:\SDL3\x86_64-w64-mingw32 --zlib C:\zlib
powershell -ExecutionPolicy Bypass -File build-launcher.ps1
python pack.py
```

`pack.py` writes the finished Import edition to `build/`. For the Complete edition, with your own games already inside, import all 15 games into that build once and run `python pack.py --complete FOLDER`. `finalbuild.ps1` makes a setup program for each zip it finds. Use `--only tennis,kart` to build single games. A second build only recompiles what changed.

## What is where

| Folder | Contents |
| --- | --- |
| `recompiler/` | Java bytecode to C++ converter |
| `runtime/` | Phone API (graphics, sound, saves, text) on top of SDL3 |
| `games/` | One Windows host per game: window, input, widescreen, menus |
| `patches/`, `tools/` | Changes applied to the converted code before compiling |
| `mods/` | English translations |
| `Launcher.cs`, `GameData.cs` | Launcher, and the importer that reads sounds, texts and art from the player's own files |

Sonic Golf DX is a separate Windows adaptation written for this project; it only reads its course, art and sound data from the JAR.

## Importing

The launcher checks each JAR and copies or converts what the game needs into its own folder. Sonic Hopping 2 also needs the `.sp` file that belongs to it; keep it next to the JAR. Sonic Jump 2 was only released in Portuguese and Spanish; its English text in `mods/jump2/lang.json` was written for this project.

`runtime/stb_image.h` is public domain. SDL3 is under the zlib license (`licenses/SDL3.txt`).

The MIT license covers the code only. The artwork, logos and screenshots in `assets/` and the names belong to SEGA and their other owners.
