# Build Book Warfare on Windows

Install Unreal Engine **5.5** from the Epic Games Launcher. In Visual Studio Installer, install Visual Studio 2022 with **Game development with C++**, the MSVC v143 x64/x86 tools and Windows SDK 10.0.22621.0. If UnrealBuildTool asks for the compiler used for UE 5.5, the Individual components tab offers MSVC v143 14.38 (VS 17.8). Epic used that compiler and SDK on its 5.5 build farm. [Install Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/install-unreal-engine?application_version=5.5) · [UE 5.5 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-5-release-notes?application_version=5.5)

Download the source ZIP from the latest release, or clone the project into a local folder. Both include the campus, native art inputs and build scripts. [Source ZIP for v0.4.3](https://github.com/dev1niscool/Book-Warfare/archive/refs/tags/v0.4.3-source.zip) · [Latest release and checksums](https://github.com/dev1niscool/Book-Warfare/releases/latest)

```powershell
git clone https://github.com/dev1niscool/Book-Warfare.git
```

If you download the separately packaged `Book-Warfare-UE5-Source.zip`, compare its SHA-256 with the entry for that filename in the release’s `SHA256SUMS.txt`. PowerShell prints the hash with `Get-FileHash .\Book-Warfare-UE5-Source.zip -Algorithm SHA256`. If Windows marks a downloaded ZIP as blocked, right-click it, open **Properties**, and select **Unblock** before extracting. This keeps the normal script policy for the rest of the PC.

Close the Unreal Editor and double-click **Build-and-Play.cmd** in the repository. It builds and tests the game, then launches it. The window stays open if a build step fails.

To package without launching, run this command from PowerShell in the repository root.

```powershell
powershell -NoProfile -ExecutionPolicy RemoteSigned -File .\Build-Windows.ps1
```

The script finds the Unreal installation registered for the project or the standard Epic Games installation directory. For a custom engine installation, pass its directory directly.

```powershell
.\Build-Windows.ps1 -EngineRoot 'D:\Epic Games\UE_5.5'
```

For UE 5.8.4, point the launcher at the engine folder you installed. The game and editor targets use that engine’s build settings and header include order. The project still selects UE 5.5 for automatic discovery. A full UE 5.8.4 build has yet to be verified.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Build-Windows.ps1 -EngineRoot 'D:\Epic Games\UE_5.8' -Play
```

The script compiles the editor target, then starts the full editor in unattended mode to import the materials and all three levels of detail for each tree. Only after the editor confirms asset preparation in the current run’s `Reports/Materials.log` does the script continue. It runs the project's Unreal automation tests, then cooks and packages a Win64 Development build. It also exercises a team match, a private 1v1 room and a solo practice duel using the packaged game. It prints the launcher and test report paths when it finishes. [Unreal build and packaging operations](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine?application_version=5.5)

## Play or share

Double-click `Saved\Builds\<run>\Windows\BookWarfare.exe`. To share a build, zip the entire `Windows` folder. Friends playing the packaged game can use the included prerequisite installer under `Engine\Extras\Redist\en-us` if their Windows installation needs the Visual C++ runtime.

For a private duel, select **Host 1v1** in the launch lobby. Use **Copy address** in the reading room to share the host's local address (for example `192.168.1.20:7777`). Your friend enters it under **Join by address**. When both players select **Ready**, a three-second countdown starts. Either player can choose **Unready** during the countdown. Play begins when both copies have loaded the continuous Harvard campus. To play alone, choose **Practice 1v1 with a bot**. The launch lobby also offers **Host team deathmatch** and **Play solo with bots**.

Use WASD and the mouse to move and look. Press **Q** to ride or park the kick scooter, which reaches 16 m/s. Hold **Left Shift** to sprint and hold **left mouse** to cast on foot. **Space** jumps, **Tab** shows standings while held and **Esc** opens match controls. The HUD tracks the nearest of twelve landmarks as you travel. Surviving players keep their positions between team rounds. [Controls and scoring](../README.md#move-and-cast)

For internet play, friends can use a publicly reachable IPv4 address or a DNS name such as `books.example.org:7777`. Allow the game's UDP port through the host firewall and forward it to the host PC on networks that use a router with NAT. Players on the same virtual LAN can also use the host's address on that network. Omitting the port uses 7777.

The `<run>` folder name includes the build time. Each run has its own archive and test reports. Set `-OutputRoot 'D:\Games\BookWarfareBuilds'` to choose a different parent directory.

To scan the package you will distribute with Microsoft Defender, run the following on the build PC with Defender active. Substitute the actual archive path.

```powershell
Start-MpScan -ScanType CustomScan -ScanPath 'D:\Games\BookWarfareBuilds\<run>\Windows'
```

## Verify a build

Asset preparation writes `Reports\Materials.log`. The editor automation report is `Reports\Automation\index.json`. A failing test, an empty suite or a missing report stops packaging. The packaged smoke test saves separate `Team`, `Duel` and `Practice` logs under `Reports\Multiplayer\<session>`. It launches real game processes on loopback and checks these outcomes.

- In a team match, the host and remote player load the campus. Bots score, the remote player receives the updated score, and a defeated mascot respawns.
- In a private duel, the host can ready up alone. A guest takes the second seat and a third process receives the full-room message. The guest can unready during the countdown. When both players ready again, the server waits for both PCs to confirm the campus is loaded before starting the round clock. The match has two human players and zero bots. After the guest leaves, the host returns to the room unready and a replacement can join. Both players mount and dismount while the other observes, and the test checks casting in both modes. The rematch uses the campus already in memory.
- In a practice duel, the bot occupies the second seat. After the local player readies up and confirms the campus has loaded, the round starts with one human and one bot.

The local test controls send ready, unready and leave actions through the packaged Development game's normal lobby handlers. Rendering, audio, controls and a connection between two separate PCs still require an interactive playtest.

To repeat the packaged checks, use the path printed by the build.

```powershell
.\Scripts\Test-PackagedGame.ps1 -PackageDirectory 'D:\Games\BookWarfareBuilds\<run>\Windows'
```

Standalone smoke runs save logs under `Saved\Smoke\<session>`. Pass `-SkipSmoke` to the build script when you only need a package and an editor automation report.

## About the editor MCP tutorial

The linked tutorial uses the experimental Unreal MCP plugin in **Unreal Engine 5.8**. It connects a coding client to a live editor with the project open. Book Warfare's 5.5 build and test commands use UnrealBuildTool, the editor command-line executable and AutomationTool, all included with the engine. [Community tutorial](https://dev.epicgames.com/community/learning/tutorials/DEKE/using-the-unreal-engine-5-mcp-server-with-claude-code-codex-cli-and-cursor) · [Author's full walkthrough and prerequisites](https://unrealops.substack.com/p/using-the-unreal-engine-5-mcp-server)
