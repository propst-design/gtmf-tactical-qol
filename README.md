# GTMF Tactical QoL Overlay

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE) ![Status: Early WIP](https://img.shields.io/badge/Status-Early%20WIP-orange.svg)

> [!WARNING]
> **Early Work-in-Progress (WIP):** This mod is in active early development. Expect rough edges, bugs, and frequent changes as features are tested and refined. Please back up any important campaign saves before use and report issues on the [Issues](https://github.com/propst-design/gtmf-tactical-qol/issues) page.

A lightweight, 100% Co-op lockstep-safe **Universal Plugin** (`gtmf_plugins/gtmf_tactical_qol/`) for **Graviteam Tactics: Mius-Front** (Single-Player and Co-op).

## Features

- **Clickable Tactical Toolbar (Top-Right)**:
  - **`COVER`** (`Alt+C`): Left-click toggles Cover Inspector; Right-click toggles Natural Cover.
  - **`LOS`** (`Alt+R`): Toggles Live Rangefinder, Terrain LOS & Hull-Down Helper.
  - **`RINGS`** (`Alt+G`): Toggles terrain-draped `250m / 500m / 1.0km / 1.5km` range rings.
  - **`COMMS`** (`Alt+L`): Toggles the HQ Command-Link Visualizer.
  - **`MORE` / `CAMS`** (`Alt+Q`): Opens the Drawer with **`NAT COVER`**, **`CAM PINS`**, **`OPTICS`** (`Alt+O`), **`CMD VIEW`** (`Alt+M`, right-click for Strict), **`BATTLE FEED`** (`Alt+F`), and clickable **`CAM 1..4`** + **`SET`** buttons.
  - **`-` / `QOL`**: Collapses the toolbar down to a single unobtrusive `QOL` button.
- **Diegetic Commander View (`Alt+M`)**: Opt-in realism mode tethering the 3D camera near living friendly units with realistic cupola altitude limits (Standard `45m / 12m` or Strict `18m / 6m`).
- **Battle Event Feed (`Alt+F`, `Alt+J`)**: Clickable top-left alert ticker for vehicle KOs, immobilizations, heavy squad losses, and **fog-of-war-gated** enemy armor contacts (only alerts when genuinely spotted).
- **Historical WW2 Optical Reticles (`Alt+O`, right-click `OPTICS` to cycle)**: Choose between **Dienstglas 6×30**, **Soviet B6×30**, **German TZF 9b / 12** (7-triangle stadiametric sight + range drum arc), and **Soviet TMFD-7 / PT-4-7** (crosshairs + AP/HE ballistic drop ladder).
- **Cover & Entrenchment Inspector (`Alt+C`)**: Highlights real cover slots around your cursor/selected unit, color-coded by quality (Fortification, Dug Trench, Building, Shell Crater, Natural Cover).
- **Live Rangefinder, Terrain LOS & Hull-Down Helper (`Alt+R`, `Alt+G`)**: Shows exact range, elevation delta, slope angle, and whether terrain gives **Terrain Clear**, **Hull-Down / Partial Mask** (with a `CREST` marker), or **Ridge Blocked**, plus terrain-draped `250m / 500m / 1.0km / 1.5km` range rings.
- **Camera Bookmarks (`Ctrl+Alt+1..4` save, `Alt+1..4` jump, or `SET` / `CAM 1..4` buttons)**: Save up to 4 tactical camera positions per battle and snap between flanks instantly.

## Installation

Install directly via **GTMF Mod Manager** (Catalog or drag-and-drop `gtmf-tactical-qol-v1.3.0.zip`). Works alongside `gtmf-coop` and `gtmf-trench-dig`.

## Configuration

Edit `gtmf_tactical_qol.ini` (preserved across Mod Manager updates) to customize default toggles, inspection radius, or vehicle/infantry hull-down heights.
