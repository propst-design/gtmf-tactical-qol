# GTMF Tactical QoL Overlay

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE) ![Status: Early WIP](https://img.shields.io/badge/Status-Early%20WIP-orange.svg)

> [!WARNING]
> **Early Work-in-Progress (WIP):** This mod is in active early development. Expect rough edges, bugs, and frequent changes as features are tested and refined. Please back up any important campaign saves before use and report issues on the [Issues](https://github.com/propst-design/gtmf-tactical-qol/issues) page.

A lightweight, 100% Co-op lockstep-safe **Universal Plugin** (`gtmf_plugins/gtmf_tactical_qol/`) for **Graviteam Tactics: Mius-Front** (Single-Player and Co-op).

## Features

- **Clickable, Draggable Tactical Toolbar (Top-Right, Auto-Scaled for 1080p/1440p/4K)**:
  - Drag the toolbar anywhere inside the safe HUD area; your position and toggle preferences auto-save to `gtmf_tactical_qol.ini`.
  - **`COVER`** (`Alt+C`): Left-click toggles Cover Inspector (with directional firing chevrons & hover callouts); Right-click toggles Natural Cover.
  - **`LOS`** (`Alt+R`): Toggles Live Rangefinder, Building-Aware Terrain LOS & Hull-Down Helper.
  - **`RINGS`** (`Alt+G`): Left-click toggles terrain-draped range rings; Right-click cycles ring distance presets (`Default / INI`, `Infantry / AT 100-600m`, `Heavy Armor 500-2000m`).
  - **`COMMS`** (`Alt+L`): Toggles the HQ Command-Link Visualizer.
  - **`MORE` / `CAMS`** (`Alt+Q`): Opens the Drawer with **`NAT COVER`**, **`CAM PINS`**, **`OPTICS`** (`Alt+O`), **`NIGHT RET`** (`Alt+N`), **`CMD VIEW`** (`Alt+M`, right-click for Strict), **`FEED`** (`Alt+F`), **`BACK CAM`** (`Alt+B`), **`HOP HQ`** (`Alt+H`), and clickable **`CAM 1..4`** + **`SET`** buttons.
  - **`-` / `QOL`**: Collapses the toolbar down to a single unobtrusive `QOL` button.
- **Diegetic Commander View (`Alt+M`, `Alt+H` to hop units)**: Opt-in realism mode tethering the 3D camera near living friendly units with realistic cupola altitude limits (Standard `45m / 12m` or Strict `18m / 6m`) and a terrain-draped boundary ring when approaching the tether edge.
- **Battle Event Feed (`Alt+F`, `Alt+J` to cycle recent alerts, `Alt+B` to return)**: Clickable top-left alert ticker with role-specific alerts (Tank, AT Gun, MG/Mortar, HQ, Squad), countdown progress bar, and **fog-of-war-gated** enemy contacts.
- **Historical WW2 Optical Reticles (`Alt+O`, `Alt+N` night glow, right-click `OPTICS` to cycle)**: Auto-matches your faction by default (`Auto` -> **Dienstglas 6×30** or **Soviet B6×30**) or cycles **German TZF 9b / 12** and **Soviet TMFD-7 / PT-4-7**, with live ViewProj-calibrated milliradians, circular lens vignette, and center rangefinder.
- **Cover & Entrenchment Inspector (`Alt+C`)**: Highlights real cover slots around your cursor/selected unit with directional firing arcs, hover callouts, and color-coded quality tiers.
- **Live Rangefinder, Terrain LOS, Hull-Down & Armor Aspect Helper (`Alt+R`, `Alt+G`)**: Shows exact range, elevation delta, slope angle, a compact bottom-center **LOS Elevation Cross-Section** profile (`show_elev_profile`), whether terrain gives **Terrain Clear**, **Hull-Down / Partial Mask** (`CREST`), **Building Obstructed** (`BLDG`), or **Ridge Blocked**, plus a terrain-draped `±30°` frontal-armor wedge & aspect readout (`FRONT` / `OBLIQUE` / `FLANK` / `REAR`) for selected vehicles/AT guns, and customizable terrain-draped range rings (`ring_distances_m` + right-click presets).
- **Camera Bookmarks (`Ctrl+Alt+1..4` save, `Alt+1..4` jump, or `SET` / `CAM 1..4` buttons)**: Save up to 4 tactical camera positions per battle and snap between flanks instantly.

## Installation

Install directly via **GTMF Mod Manager** (Catalog or drag-and-drop `gtmf-tactical-qol-v1.6.0.zip`). Works alongside `gtmf-coop` and `gtmf-trench-dig`.

## Configuration

Edit `gtmf_tactical_qol.ini` (preserved across Mod Manager updates) to customize default toggles, inspection radius, or vehicle/infantry hull-down heights.
