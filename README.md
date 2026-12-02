# Book Warfare

**River Rapscallions vs. Quad Crusaders. First team to 25 kills wins.** Play as a flying library book with an enchanted quill in this first-person team deathmatch on a surveyed Harvard campus. Every rival book is another player or a bot that can fire back. Built for Windows in Unreal Engine 5.5.

![First-person view of an enchanted quill and rival flying books outside Widener Library](Docs/Images/river-quad-duel.webp)

*Blender preview of a duel outside Widener, made with the shipped campus geometry and the quill and book designs. Lighting is an offline approximation.*

## Play on Windows

Download and extract the [source release](https://github.com/dev1niscool/Book-Warfare/releases/latest). Install Unreal Engine 5.5 and Visual Studio 2022 with the Game development with C++ workload, then double-click **Build-and-Play.cmd**. It compiles the project, runs the Unreal tests, packages the game and opens it. After that, use the packaged **BookWarfare.exe**. Friends can use a copy of the same packaged Windows folder as the host without installing Unreal Editor. [Windows build and test guide](Docs/Windows.md)

A solo match starts in Tercentenary Theatre, between Widener Library and Memorial Church. Press **M** to host a match or join a friend. On the same LAN, enter the address shown by the host. A remote friend can use a reachable IPv4 address or DNS name such as `books.example.org:7777`. Internet hosting requires UDP port 7777 to reach the host PC. The host runs the match and awards points. Bots fill empty places up to six contestants.

| Control | Action |
| --- | --- |
| W A S D and mouse | Move and look around |
| Left Shift | Sprint |
| Space | Jump |
| Hold left mouse | Fire a stream of magical ink bolts from your quill |
| Hold Tab | See the team standings, kills, deaths and K/D |
| M or Esc | Open match controls |

## Winning a round

Each book starts with three pages. Each rival ink hit removes a page. Landing the last hit credits one kill to you and one to your team. Bolts travel through the world, so you can see them coming and dodge. The River books wear a gold wave and the Quad books wear four gold squares. Friendly ink passes through teammates. After an elimination your book rebinds at the current field in three seconds, with a 1.5-second shield that gives you time to get your bearings before firing resumes.

| Opposing books eliminated in one life | Streak honor |
| ---: | --- |
| 3 | John Harvard Scholar |
| 5 | Double Concentration |
| 8 | Hoopes Prize |

A death resets your streak. Each kill counts equally toward the team score. The match ends at 25 kills or after three minutes. The higher kill total wins at the bell and a tie shares honors. Ten seconds of Brain Break precede the next Housing Day field draw. Look for **HOLLIS Hold**, **Lamont Reserve**, and **Annenberg Tray** on the bot roster. [The Harvard references behind the names](Docs/CampusReferences.md)

## The campus

The game uses the continuous Harvard map from the walkthrough. Twelve outdoor fields rotate through Tercentenary Theatre, Old Yard, seven River House courts and lawns, Radcliffe Quadrangle, Radcliffe Yard and Cambridge Common. The survey stays loaded between rounds. Cambridge’s street-light inventory places 1,124 poles around the map. The acorn lamps in Harvard Square and hanging teardrops along Memorial Drive use shapes based on the city’s lighting-study photographs. The positions and head counts come from the inventory, while heights and arm angles are estimates. Red brick, limestone, glass and slate use a simplified material palette, and the mesh keeps the authored façade details, gates and rooflines.

![Widener Library and its steps, seen from Tercentenary Theatre](Docs/Images/campus-survey.webp)

*Widener Library at eye level. Blender rendered this view directly from the packed campus geometry and its material palette.*

| What the packaged campus contains | Count |
| --- | ---: |
| Visible triangles | 1,269,001 |
| Collision triangles | 332,301 |
| Spatial tiles | 120 |
| Placed trees | 8,210 |
| Surveyed street-light poles | 1,124 |
| Lamp heads on those poles | 1,221 |
| Registered window positions used by the exporter | 41,326 |
| Source municipal 3D mesh records | 2,739 |

The exporter measured each field against buildings, gate piers, trees, roads and water to place respawning books in clear space. The manifest records the source revision, field coordinates, geometry counts and SHA-256 hash of the packaged survey. [Survey manifest](Content/Campus/Survey.json) · [Data credits and export method](Content/Campus/SOURCES.md) · [Original walkthrough and source atlas](https://github.com/dev1niscool/harvard-simulator/tree/3e7425cff3eb7766dd7de9458cae1443a17e6bf6)

## Design and verification

The design study examines Trapstar Games’ two Hood Warfare titles, their official trailers and the separate browser project linked as a reference. The companion study follows five public game projects, including three whose authors describe using AI. Both studies connect a game mechanic to evidence and a playtest. The book models, quills, ink effects and synthesized sounds are original to this game. [Hood Warfare design study](Docs/DesignStudy.md) · [Open-source comparisons](Docs/OpenSourceStudy.md)

Repository checks validate the campus data, compile the portable C++ tests and scan the checkout with ClamAV. The Windows builder separately checks the engine tests, cooked content, campus loading, a bot kill, a subsequent respawn and team-score replication in a packaged two-process multiplayer session. This source release was prepared on Linux. An Unreal Editor build, interactive playtest and Windows executable are pending verification on a Windows machine with the engine. [Verification workflow](.github/workflows/verify.yml) · [Windows guide](Docs/Windows.md)
