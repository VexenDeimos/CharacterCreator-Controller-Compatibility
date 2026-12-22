# Character Creator Controller Compatibility

An SFSE plugin by VexenDeimos that improves native controller support in
Starfield's Character Creator and Enhance! menus. It is a standalone optional
download on the Bare Frontier Nexus Mods page. Bare Frontier is not required.

## Features

- Native PlayStation and Xbox/XInput controller support, with matching glyphs.
- CharGenMenu preset navigation, including D-pad navigation through the mod and
  local preset lists and Left/Right switching between Faces and Bodies.
- Controller shortcuts for loading, saving and deleting eligible local presets.
  Presets supplied by installed mods cannot be deleted through this function.
- In-game virtual keyboard for CharGenMenu preset filenames and character names.
  Character naming works in the vanilla Character Creator as well.
- Existing character names are prefilled when editing. Applying a new name
  does not finish character creation; cancel does not apply the draft.
- Physical keyboard and mouse editing remain available. Save Preset confirmation
  uses Enter with keyboard/mouse and Cross/A with a controller.
- No replacement SWF files, ESP/ESM/ESL, or Papyrus scripts.

## Requirements and compatibility

Required:

- Starfield Script Extender (SFSE), matching your installed game version.
- Address Library for SFSE Plugins, matching your installed game version.

Optional:

- CharGenMenu: required only for the additional CharGenMenu preset features.
- VCO: compatible, not required.
- Bare Frontier: compatible, not required.
- Starfield Advanced DualSense (SAD): optional for native DualSense USB.
  Native DualSense Bluetooth needs SAD or another compatible input provider.
  The plugin does not provide Bluetooth transport itself.

Xbox support uses Starfield's native Xbox/XInput mode. The development builds
were verified in game with DualSense USB, DualSense Bluetooth, and Xbox/XInput
mode, as well as the vanilla Character Creator and physical keyboard.

## Installation

Install through your mod manager or extract the release archive so the DLL is
located at:

```
Starfield/Data/SFSE/Plugins/CharacterCreator_ControllerCompatibility.dll
```

Launch the game using SFSE. No INI configuration is required.

If upgrading from an internal development build, remove
`CharacterCreator_DualSenseCompatibility.dll` from all active mod folders.
Never load both DLLs. No other mod's files need to be overwritten.

## Controls

### CharGenMenu Preset tab

| Action | PlayStation | Xbox |
|---|---|---|
| Navigate presets | D-pad Up/Down | D-pad Up/Down |
| Switch Faces/Bodies | D-pad Left/Right | D-pad Left/Right |
| Load selected preset | Cross | A |
| Save Preset | L3 | LS |
| Delete selected local preset | Triangle | Y |
| Finish | Square | X |

### Virtual keyboard

| Action | PlayStation | Xbox |
|---|---|---|
| Navigate | D-pad | D-pad |
| Select key | Cross | A |
| Backspace | Square | X |
| Space | L1 | LB |
| Apply text (Done) | Triangle | Y |
| Cancel | Circle | B |

The on-screen CASE, CLEAR, SPACE, DELETE and DONE keys can also be selected.
After closing the preset filename keyboard, press L3/LS to reopen it.
The preset is saved only when you confirm the original Save Preset dialog.
To edit the character name, choose Name Character with Cross/A; press it again
to reopen the keyboard. There is no separate L3/LS shortcut on this prompt.

## Build from source

Use PowerShell 7, xmake, an appropriate Windows x64 C++ toolchain, and a
compatible CommonLibSF source checkout in `lib/commonlibsf`. The build script
can copy your previously working CommonLibSF checkout from Bare Frontier
or from another path supplied via `-CommonLibSFSource`. Bare Frontier is not
a build dependency beyond this convenience path, and it is not required in game.

From the existing project directory:

```powershell
.\Build-CharacterCreatorCompatibility-v1.0.0.ps1
```

The script validates the source version, builds and runs the three test
targets, builds the release DLL and prints its location and SHA256 hash.
If your project is at a different location, supply `-ProjectRoot`.

Package only the newly built
`build/windows/x64/releasedbg/CharacterCreator_ControllerCompatibility.dll`
under `Data/SFSE/Plugins/` for the runtime archive. Do not package development
DLLs or build dependencies.

## Troubleshooting

The plugin log is `CharacterCreator_ControllerCompatibility.log` in the
Starfield SFSE log directory (normally Documents/My Games/Starfield/SFSE).
If you report an issue, include the log, your controller type and connection
method, and which optional Character Creator mods you use.

## License

GPL-3.0. See LICENSE. Thanks to the SFSE, Address Library and CommonLibSF
developers for making native Starfield modding possible.
