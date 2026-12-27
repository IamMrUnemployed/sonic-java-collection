# Sonic Java Collection

**Developed by MrUnemployed**

An unofficial Windows project that brings together a collection of classic Sonic mobile game ports in a unified desktop launcher. The launcher supports windowed and fullscreen display, resolution and scaling options, title-bar frame-rate statistics, keyboard and controller configuration, and one-time game import.

The collection catalog covers 15 titles, including Sonic Unleashed, Sonic Jump and Jump 2, Sonic Runners Adventure, Sonic & All-Stars Racing, Sonic Racing Kart, Sonic Tennis, Sonic Golf, Sonic Golf DX, Sonic Hopping and Hopping 2, Shadow Shoot, Sonic Advance, Sonic Cricket and Sonic Olympics.

## Source status

This repository contains the recovered launcher, installer front end, build recipes and catalog metadata. It is an initial source snapshot. It does not include the individual game runtimes or original game files, audio, art, generated game code, resource archives or release binaries. The build recipes refer to local assets and private packaging inputs that are not provided.

- Launcher.cs and Launcher.xaml: Windows launcher and interface (historically in src/).
- Wizard.cs, Wizard.xaml and setup20.cs: installer code and interface.
- build-launcher.ps1 and finalbuild.ps1: original development build recipes.
- catalog.json and import-catalog.json: collection metadata and game-file validation mappings.

There are no downloadable game builds on this repository yet. A distribution audit and reproducibility check are required before a public release.

The original Sonic games are the property of their respective rights holders. This is an independent, non-commercial project and is not endorsed by SEGA or the original developers.
