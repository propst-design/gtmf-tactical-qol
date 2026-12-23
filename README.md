# GTMF Tactical QoL Overlay

A lightweight, 100% Co-op lockstep-safe **Universal Plugin** (`gtmf_plugins/gtmf_tactical_qol/`) for **Graviteam Tactics: Mius-Front** (Single-Player and Co-op).

## Features

- **Clickable Tactical Toolbar (Top-Right)**:
  - **`COVER`** (`Alt+C`): Left-click toggles Cover Inspector; Right-click toggles Natural Cover.
  - **`LOS`** (`Alt+R`): Toggles Live Rangefinder, Terrain LOS & Hull-Down Helper.
  - **`RINGS`** (`Alt+G`): Toggles terrain-draped `250m / 500m / 1.0km / 1.5km` range rings.
  - **`CAMS`** (`Alt+Q`): Opens the Bookmark & Options Drawer with **`NAT COVER`**, **`CAM PINS`**, and clickable **`CAM 1..4`** + **`SET`** buttons.
  - **`-` / `QOL`**: Collapses the toolbar down to a single unobtrusive `QOL` button.
- **Cover & Entrenchment Inspector (`Alt+C`)**: Highlights real cover slots around your cursor/selected unit, color-coded by quality (Fortification, Dug Trench, Building, Shell Crater, Natural Cover).
- **Live Rangefinder, Terrain LOS & Hull-Down Helper (`Alt+R`, `Alt+G`)**: Shows exact range, elevation delta, slope angle, and whether terrain gives **Terrain Clear**, **Hull-Down / Partial Mask** (with a `CREST` marker), or **Ridge Blocked**, plus terrain-draped `250m / 500m / 1.0km / 1.5km` range rings.
- **Camera Bookmarks (`Ctrl+Alt+1..4` save, `Alt+1..4` jump, or `SET` / `CAM 1..4` buttons)**: Save up to 4 tactical camera positions per battle and snap between flanks instantly.

## Installation

Install directly via **GTMF Mod Manager** (Catalog or drag-and-drop `gtmf-tactical-qol-v1.0.0.zip`). Works alongside `gtmf-coop` and `gtmf-trench-dig`.

## Configuration

Edit `gtmf_tactical_qol.ini` (preserved across Mod Manager updates) to customize default toggles, inspection radius, or vehicle/infantry hull-down heights.
