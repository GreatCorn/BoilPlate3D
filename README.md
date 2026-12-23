# BoilPlate3D (BP3D)

<p align="center">
    <a href="https://github.com/GreatCorn/BoilPlate3D/blob/main/LICENSE.txt"><img alt="License" src="https://img.shields.io/github/license/GreatCorn/BoilPlate3D"/></a>
    <a href="https://github.com/GreatCorn/BoilPlate3D/releases/"><img alt="Release" src="https://img.shields.io/github/v/release/GreatCorn/BoilPlate3D"/></a>
</p>

<p align="center"><img src="docs/logo_h.png"/></p>

## Warning! Work in progress

The project is currently under (semi-)active development by a single person and needs more polishing and testing. If you encounter any bugs, crashes or unexpected behavior, please <a href="https://github.com/GreatCorn/BoilPlate3D/issues">submit an issue</a> with the details of your setup and WinAPI host. 

***

BP3D (short for BoilPlate3D) is a MASM-compatible (ideally targeting other MASM-compatible assemblers) framework that aims to reduce the amount of redundant boilerplate code by providing a generalized but flexible Win32 form API.

BP3D implements an event-driven form API to easily and quickly create and manage windows, oriented toward developing 3D graphics with OpenGL. It supports automatic configuration of keyboard, mouse, and joystick input. The forms also provide multiple display device functionality. BP3D started along with a game development project, focused on the OpenGL fixed-function pipeline, but was later generalized and restructured into a framework that can be set up with other graphics APIs. Though, realistically, the only reason it exists is that, at the time of making it, I didn't know how to do static linking in MASM. BP3D can be included in a MASM-compatible project and used as-is (with direct access to data fields), or compiled into a dynamic library (to use with helper procedures).

Various BP3D extensions (src\\\*.inc) exist, but for now are generally not as well structured or generalized. The necessity of the existence of some is also debatable. More information can be found in each of the extension's header.

The version numbers supplied in the headers are individual for each extension (and the main BP3D.asm). Version 1.0 is to be considered feature-complete and fully documented. Suffixes like 'ac' (alpha candidate), 'bc' (beta candidate), and 'rc' (release candidate) may be added at the end of the version number to signify minor changes/fixes to the established feature suite for that version. Though generally abstract, the absence of these suffixes or a lower version number may indicate that an extension is experimental or needs stronger justification for its presence.

## WinAPI client support

BP3D aims to support various WinAPI clients out-of-the-box, with minimal (if any) configuration. The targeted (tested) supported clients include:

- Windows 98SE, ME, 2000 (additional tweaking may be required, some APIs may not be present, see BP_COMPATIBILITY_W9X)
- Windows XP - 11
- ReactOS
- Wine (Android (<a href="https://github.com/brunodev85/winlator">Winlator</a>), Linux, BSD)

## Assembler support

BP3D was built with future x64 support in mind, but that idea has largely been abandoned; x64 compatibility remains unfinished, untested and will likely be removed in the future. Right now, BP3D compileability is tested and actively maintained with: MASM32 and <a href="https://www.terraspace.co.uk/uasm.html">UASM</a> (2.57 32-bit). <a href="https://github.com/nidud/asmc">ASMC</a> (2.37.36, 32-bit) is also supported, but not as actively tested. TASM support is not considered due to the unavailability of supported WinAPI headers. BP3D supports MASM32 and <a href="https://www.terraspace.co.uk/uasm.html#p7">WinInc</a> (2.10) Windows include files (headers and libs).

***

Copyright © 2025-2026 Yevhenii Ionenko (aka GreatCorn). All rights reserved.

Licensed under the terms of the MIT license (see <a href="https://github.com/GreatCorn/BoilPlate3D/blob/main/LICENSE.txt">LICENSE.txt</a>).

https://greatcorn.github.io/me/
