# Book Warfare

The library wants its books back. Pick up a brass date stamp and play for the **Crimson Quills** or the **Blue Margins** in a first-person campus sport for Windows, built in Unreal Engine 5.5.

![Three airborne book mascots outside Widener Library in Harvard Yard](Docs/Images/widener-books.webp)

*Offline Blender illustration of Widener Library and the book mascots.*

## Play on Windows

Download and extract the [source release](https://github.com/dev1niscool/Book-Warfare/releases/latest). Install Unreal Engine 5.5 and Visual Studio 2022 with the Game development with C++ workload, then double-click **Build-and-Play.cmd**. It compiles the project, runs the Unreal tests, packages the game and opens it. After that, use the packaged **BookWarfare.exe**. Friends can use a copy of the entire packaged Windows folder without installing Unreal Editor. [Windows build and test guide](Docs/Windows.md)

A solo match starts in Tercentenary Theatre, between Widener Library and Memorial Church. Press **M** to host a match or join a friend. On the same LAN, enter the address shown by the host. A remote friend can use a reachable IPv4 address or DNS name such as `books.example.org:7777`. Internet hosting requires UDP port 7777 to reach the host PC. The host runs the match and awards points. Bots fill empty places up to six contestants.

| Control | Action |
| --- | --- |
| W A S D and mouse | Move and look around |
| Left Shift | Sprint |
| Space | Jump |
| Left mouse | Stamp the book under the reticle |
| Hold Tab | Check scores, returns and teams |
| M or Esc | Open match controls |

## Winning a round

Stamp a floating book for one point. A crowned gold **First Edition** is worth two. The reticle shows which book is in reach, and a bell and spray of paper slips confirm the return. A returned book comes back after 2.5 seconds. Players and bots compete for the same copies, so two simultaneous stamps can earn only one return.

Chain returns within eight seconds to make the **Dean’s List** on the third stamp, earn a **Double Major** on the fifth, and reach **Tenure Track** on the eighth. The first team to 36 points wins. When 150 seconds expire, the higher score wins and equal scores share honours. After ten seconds of recess, both teams move to the next field.

## The campus

The game uses the continuous Harvard map from the walkthrough. Twelve outdoor fields rotate through Tercentenary Theatre, Old Yard, seven River House courts and lawns, Radcliffe Quadrangle, Radcliffe Yard and Cambridge Common. The survey stays loaded between rounds. Red brick, limestone, glass and slate use a simplified material palette, and the mesh keeps the authored façade details, gates and rooflines.

![Widener Library and its steps, seen from Tercentenary Theatre](Docs/Images/campus-survey.webp)

*Widener Library at eye level. Blender rendered this view directly from the packed campus geometry and its material palette.*

| What the packaged campus contains | Count |
| --- | ---: |
| Visible triangles | 1,269,001 |
| Collision triangles | 332,301 |
| Spatial tiles | 120 |
| Placed trees | 8,210 |
| Registered window positions used by the exporter | 41,326 |
| Source municipal 3D mesh records | 2,739 |

The exporter measured each field against buildings, gate piers, trees, roads and water to place team spawns and books in clear space. The manifest records the source revision, field coordinates, geometry counts and SHA-256 hash of the packaged survey. [Survey manifest](Content/Campus/Survey.json) · [Data credits and export method](Content/Campus/SOURCES.md) · [Original walkthrough and source atlas](https://github.com/dev1niscool/harvard-simulator/tree/3e7425cff3eb7766dd7de9458cae1443a17e6bf6)

## Design and verification

The design study examines Trapstar Games’ two Hood Warfare titles, their official trailers and the separate browser project linked as a reference. The companion study follows five public game projects, including three whose authors describe using AI. Both studies connect a game mechanic to evidence and a playtest. The courier models, book mascots, stamps and synthesized sounds are original to this game. [Hood Warfare design study](Docs/DesignStudy.md) · [Open-source comparisons](Docs/OpenSourceStudy.md)

Repository checks validate the campus data, compile the portable C++ tests and scan the checkout with ClamAV. The Windows builder separately checks the engine tests, cooked content, campus loading, bot scoring and score replication in a packaged two-process multiplayer session. This source release was prepared on Linux. An Unreal Editor build, interactive playtest and Windows executable are pending verification on a Windows machine with the engine. [Verification workflow](.github/workflows/verify.yml) · [Windows guide](Docs/Windows.md)
