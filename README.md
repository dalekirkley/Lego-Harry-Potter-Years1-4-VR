# LEGO Harry Potter: Years 1â€“4 â€” Tabletop VR

A work-in-progress mod that lets you play the original 2010 PC release of LEGO Harry Potter: Years 1â€“4 in VR, with the world shown as a living LEGO diorama in front of you.

Status: Stage 0 built (mod loads into the game, logs, safe mode, uninstall-to-stock); waiting on PLAYTEST-0. See `docs/PHASE_PLAN.md`.

Install: `tools\install.ps1` · Uninstall + verify stock: `tools\uninstall.ps1` · Safe mode: create an empty file `lhpvr_safe_mode` in the game folder.

Ships only the mod's own files. It never includes or redistributes game files.

## Credits
- Architecture of the Direct3D 9 â†’ OpenXR bridge is based on [F.E.A.R. VR](https://github.com/DR-89/fear-vr) by DR-89 (MIT License). See its THIRD_PARTY_NOTICES.md for dependencies.
