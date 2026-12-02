# Build Book Warfare on Linux

The project targets Unreal Engine 5.5 on x86-64 Linux. Download and extract the source ZIP from the latest release, or clone the repository. [Source ZIP for v0.4.3](https://github.com/dev1niscool/Book-Warfare/archive/refs/tags/v0.4.3-source.zip) · [Latest release and checksums](https://github.com/dev1niscool/Book-Warfare/releases/latest)

For a packaged game you can open on a Windows PC, use the [Windows build guide](Windows.md).

## Install the Linux editor

Sign in to Epic Games, download the 5.5.x Linux installed build and extract the ZIP to a local drive. Set `UE_ROOT` to the extracted directory containing `Engine`. Epic's quickstart lists Ubuntu 22.04 and Rocky Linux 8, and its version table pairs UE 5.5 with the v23 Clang 18.1.0 native toolchain. If UnrealBuildTool reports a missing Linux SDK, run the engine's `Engine/Build/BatchFiles/Linux/SetupToolchain.sh` and rerun the build. [Epic Linux download](https://www.unrealengine.com/en-US/linux) · [Linux quickstart for UE 5.5](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-quickstart-for-unreal-engine?application_version=5.5) · [Linux toolchain version table](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-requirements-for-unreal-engine?application_version=5.5)

Allow space for the distribution, compiler, shader cache and packaged game. ArchWiki reports roughly 25 GB for a typical Linux editor archive and 43 GB extracted. Until the ZIP is removed, both copies occupy the drive. [ArchWiki installation notes](https://wiki.archlinux.org/title/Unreal_Engine_5)

## Build, test and play

From the repository root, run these commands as your regular user. The build script uses Bash, Python 3 and GNU coreutils.

```bash
export UE_ROOT='/opt/UnrealEngine-5.5'
./Build-Linux.sh --play
```

Each build gets its own folder under `Saved/Builds/Linux-<run>`. The script compiles the editor target and runs the full editor in unattended mode to import the campus materials and the authored tree levels of detail. A completion message in the current run’s `Reports/Materials.log` verifies this step. The launcher then runs the project's automation tests using Unreal's headless renderer and verifies a nonempty passing report. It then asks AutomationTool to build a native game, cook its content and archive it. The final output prints the path to `Linux/BookWarfare.sh`. Run that launcher again to play, or share the entire `Linux` directory. Playing with a window requires a Vulkan-capable graphics driver. [Epic build and packaging operations](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine?application_version=5.5)

For headless builds, omit `--play`. To compile and run just the editor tests, use `./Build-Linux.sh --test-only`. Inspect `Reports/Materials.log`, `Reports/Automation/index.json` and `Reports/Automation/Editor.log` in the printed run folder. To build and run the packaged multiplayer checks as well, use `./Build-Linux.sh --smoke` with PowerShell 7 (`pwsh`) installed. The shared smoke test runs a team match, opens a two-seat duel room and starts a one-bot practice duel. It checks server scoring, score replication, respawn, the ready countdown, refusal of a third player, reuse of a vacated seat and rematches on the loaded campus. It also checks that each player sees the other mount and dismount, that riding prevents casting and that dismounting restores it. The multiplayer report folder holds the process logs.

Pass `--engine-root DIR` to select an engine without setting `UE_ROOT`, or `--output-root DIR` to put new archives on a larger drive. The compiler and Unreal also write project intermediates and caches outside the archive folder.

## Play on the campus

Choose **Play solo with bots** or **Host team deathmatch** for a 3v3. To duel a friend, choose **Host 1v1** and share the address shown in the reading room. Your friend enters it in **Join by address**. Both choose **Ready** to begin the countdown. LAN and virtual LAN addresses work between peers on the same network. Internet hosts need a reachable address and a route for UDP port 7777. For a practice duel, select **Practice 1v1 with a bot**.

Use WASD and mouse to move and look. Press **Q** to mount or dismount a kick scooter with a top ground speed of 16 m/s. Sprint with **Left Shift** and cast with **left mouse** on foot. **Space** jumps, holding **Tab** shows standings and **Esc** opens match controls. The HUD names the nearest of twelve landmarks on the continuous map. Surviving players keep their positions between team rounds. [Controls and scoring](../README.md#move-and-cast)
