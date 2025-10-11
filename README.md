<h1><img src="media/logo.svg" height="24px"> TraySym</h1>
<img src="media/sampleMenu.png" align="right" height="272">

[![Platform: Windows](https://img.shields.io/badge/Platform-Windows-blue.svg)](#installation)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![GitHub Release](https://img.shields.io/github/v/release/munr0/TraySym)](https://github.com/munr0/TraySym/releases/latest)
[![GitHub Downloads](https://img.shields.io/github/downloads/munr0/TraySym/total)](https://github.com/munr0/TraySym/releases)

<br>
A lightweight (~44 KB), modern, customizable Windows system <br>tray application for quick insertion of Unicode symbols and more.
<br><br>
TraySym builds to a standalone executable with all resources <br>embedded—no dependencies required at runtime.
<br><br><br><br><br>

## Installation

### Download Release (Simple)
1. Download the `traysym.exe` executable from [Releases](https://github.com/munr0/TraySym/releases/latest)
    * Save in a convenient location
1. Run `traysym.exe` to install (double-click)
1. Add to startup at Windows Settings > Apps > Startup > traysym.exe (enable)
1. Optional: Drag icon from "hidden icons" to your taskbar for easy access

### Build from Source (Customizable)
1. Install MinGW-w64, I recommend through [MSYS2](https://www.msys2.org/)
1. Clone repo
    ```cmd
    git clone https://github.com/munr0/TraySym.git
    ```
1. Customize `symbols.yaml` (see [Customization](#customization))
1. Build and run/install using `build.bat`
    ```cmd
    cd CLONELOCATION/TraySym
    .\build.bat
    ```
1. Add to startup at Windows Settings > Apps > Startup > traysym.exe (enable)
1. Optional: Drag icon from "hidden icons" to your taskbar for easy access

## Usage

- **Left-click** icon in system tray to open the symbol picker
- **Left-click** any symbol to copy it to clipboard and close the app

## Customization

TraySym uses a simple YAML file to dynamically define your symbol grid. Personalize at will!

Inside `symbols.yaml`, declare a `symbols:` array as an m×n grid of characters/strings. Each row should have the same number of elements. Consecutive duplicate symbols automatically merge into one wider button.

### Example YAML

```yaml
symbols:
  - ['←', '↑', '→', '↓']
  - ['↖', '↗', '↘', '↙']
  - ['<---⋘', '<---⋘', '⋙--->', '⋙--->']
```
