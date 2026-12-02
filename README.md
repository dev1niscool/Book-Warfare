# Book Warfare

Challenge a friend to a first-person ink duel on Harvard's campus, or join the River Rapscallions and Quad Crusaders for a 3v3. You play a library book armed with an enchanted quill. Leave Widener's steps on foot, ride a kick scooter through Harvard Square, and dismount to cast again. The Yard, River Houses and Quad share one continuous map.

**[Download v0.4.1 source ZIP](https://github.com/dev1niscool/Book-Warfare/archive/refs/tags/v0.4.1-source.zip)** · [Latest source release](https://github.com/dev1niscool/Book-Warfare/releases/latest) · [Build on Windows](Docs/Windows.md) · [Build on Linux](Docs/Linux.md)

![Side-by-side views of the original and photographic surfaces at the entrances to Widener Library and the Fogg Museum](Docs/Images/native-surface-study.webp)

*Offline material study. Blender rendered the packed geometry of Widener’s north portico and the Fogg Museum’s Quincy Street entrance with matching cameras and light. The right column shows the new native surface maps.*

## Start playing

The download contains the Unreal project, campus assets and build scripts. Build once on a machine with Unreal Engine 5.5. Friends can then run a copy of the **entire packaged folder** on the same platform.

- **Windows** — Install Unreal Engine 5.5 and Visual Studio 2022 with the Game development with C++ workload. Extract the source and double-click **Build-and-Play.cmd**. After the first build, launch the packaged **BookWarfare.exe** directly. [Windows guide](Docs/Windows.md)
- **Linux** — Extract the UE 5.5 Linux editor and run `./Build-Linux.sh --engine-root /path/to/UE_5.5 --play` from the source directory. After the first build, use the packaged **BookWarfare.sh**. [Linux guide](Docs/Linux.md)

The former browser edition is unpublished. The repository retains its Three.js source and local development scripts. [Browser archive](web/)

## Choose a match

| Opening menu | How to play |
| --- | --- |
| **Practice 1v1 with a bot** | Ready up in the two-seat reading room for a duel against a bot. |
| **Host 1v1** | Share the address and wait for a friend. Both players ready up to start. |
| **Play solo with bots** | Enter a 3v3 team match with five bots. |
| **Host team deathmatch** | Friends can join by address. Bots fill the remaining places on the two teams. |

For a private duel, choose **Copy address** in the reading room. A friend on the same LAN pastes it into **Join by address**. For internet play, share a reachable IPv4 address or DNS name and route UDP port 7777 to the host. A shared virtual LAN also works. Either player can unready during the three-second countdown. The duel clock starts when both machines have loaded the campus. After the result, ready up for a rematch in the same room.

## Move and cast

| Control | Action |
| --- | --- |
| W A S D and mouse | Move or steer, and look around |
| Q | Mount or dismount the kick scooter. Top ground speed is 16 m/s. |
| Hold Left Shift | Sprint on foot |
| Space | Jump |
| Hold left mouse | Cast a stream of magical ink bolts on foot |
| Hold Tab | Show standings, kills, deaths and K/D |
| M or Esc | Open match controls |

The HUD names the nearest of **12 landmarks** and shows its distance as you move away. From Tercentenary Theatre you can ride to Kirkland Court, continue to Cambridge Common or head north to Radcliffe Quadrangle. Dismount where you want to fight. Opponents can tag you while you ride.

## Score a round

Each book has three pages. Each rival hit removes a page, and the last hit scores an elimination. Friendly ink passes through teammates. After an elimination, you respawn on foot near where you fell when there is room, with 1.5 seconds of protection after the three-second respawn delay. The River books wear a gold wave and the Quad books wear four gold squares.

- **Duel** — First to 10 eliminations. At the three-minute bell the higher score wins. Equal scores draw.
- **Team deathmatch** — First team to 25 eliminations, or the higher score after three minutes. A ten-second Brain Break separates rounds. The score resets and surviving books stay where they finished.

| Eliminations in one life | Streak honor |
| ---: | --- |
| 3 | John Harvard Scholar |
| 5 | Double Concentration |
| 8 | Hoopes Prize |

A death resets your streak. Look for **HOLLIS Hold**, **Lamont Reserve** and **Annenberg Tray** on the bot roster. [Harvard references behind the names](Docs/CampusReferences.md)

## How the campus was built

Cambridge's municipal 3D model supplies building positions and rooflines. The Harvard walkthrough adds photographed architectural details, Yard gates, River House courts, paths and LiDAR-informed roof corrections. Streets, paths and lawns share a level play surface. The survey manifest identifies the exact source revision, mesh and tree counts, all twelve landmark coordinates and the packed file checksum. [Survey manifest](Content/Campus/Survey.json) · [Campus data and methods](Content/Campus/SOURCES.md) · [Offline study of the full Widener mesh](Docs/Images/campus-survey.webp)

Native materials bring photographs back to specific parts of buildings, including Widener's entrance carvings and doors, Memorial Church's banners and Dunster's clock. Tiled brick, slate, concrete and paving carry surface relief and roughness. Cambridge's tree inventory places individual trunks. Trees use branching meshes and photographed foliage up close and simpler crowns at a distance. Their species and dimensions come from inventoried records and canopy measurements where available. Street lamps follow municipal pole locations and photographed Cambridge fixture designs. [Photographic material credits](Content/Campus/SurfaceSources.json) · [Tree model sources and dimensions](Art/CampusSurfaces/Foliage/SOURCES.md)

![Original simple tree shapes beside the rebuilt elm, Kirkland garden beech and conifer](Docs/Images/native-canopy-study.webp)

*Offline tree asset study. Blender rendered the exported tree meshes and textures under matching light.*

## Design and verification

The design studies trace the dueling, team play and lobby decisions to Hood Warfare's official trailers and five public game projects. The book models, quills, ink effects and synthesized sounds are original to Book Warfare. [Design study](Docs/DesignStudy.md) · [Open-source comparisons](Docs/OpenSourceStudy.md)

Repository CI checks the campus data and runs portable C++ tests for scoring, scooter rules, address parsing and duel readiness. The platform build scripts prepare native materials and tree assets, then run Unreal's automation suite. The packaged multiplayer checks cover scoring, respawns, room readiness, scooter replication, casting on foot, rematches and bot practice. In-engine visual verification and a two-computer playtest remain pending for this source release. [CI workflow](.github/workflows/verify.yml) · [Packaged multiplayer checks](Scripts/Test-PackagedGame.ps1)
