# Book Warfare

Play as a flying library book with an enchanted quill on a surveyed Harvard campus. Challenge a friend to a **1v1 duel**, practice against a bot, or play team deathmatch as the **River Rapscallions** and **Quad Crusaders**. Play the Three.js edition in a browser, or build the native Unreal Engine 5.5 game for Windows and Linux.

[![Browser gameplay showing the first-person quill and Widener Library across Tercentenary Theatre](Docs/Images/browser-match.webp)](https://dev1niscool.github.io/Book-Warfare/)

*Live browser gameplay during a 3v3 match in Tercentenary Theatre, facing Widener Library.*

## Play in a browser

**[Launch Book Warfare on GitHub Pages](https://dev1niscool.github.io/Book-Warfare/)**

- Choose **Solo play** for a practice duel or a 3v3 team match with bots. Choose a book name and one of the twelve Harvard fields. In a duel, select **Ready up** to begin.
- Choose **Host a room** to play with friends. Share **Copy link** with your opponent. Both browsers show the roster, wait for the players to ready up, and load the chosen field before the round starts. Duel rooms hold two people. Team rooms hold up to six, and bots fill the remaining positions.
- Use WASD and mouse to move and aim, Shift to sprint, Space to jump, and the left mouse button to cast. Hold Tab for standings and press Esc for the match menu. On a touchscreen, use the floating movement stick, drag to look, and press Cast to fire.

The Three.js edition runs in a WebGL 2 browser and uses the same surveyed campus, venues and scoring rules as the native game. WebRTC connects browser players to each other. Regular invite links use the public PeerJS signaling service. The room's **Manual connection** option lets a pair exchange an offer and reply when signaling is unavailable. A network that blocks all usable WebRTC paths may require a different connection. Browser multiplayer uses its own protocol and sessions are hosted by the player who created the room.

To run the browser project locally with Node.js 22.12 or later:

```bash
cd web
npm ci
npm run dev
```

Run `npm test` for the campus, match and room checks and `npm run build` to generate `web/dist`. The Pages workflow plays the packaged game in Chromium with keyboard, touch emulation and two separate browser clients before deployment. A separate test opens a public invite after publication. [Browser source](web/) · [Campus data credits](Content/Campus/SOURCES.md) · [GitHub Pages workflow](.github/workflows/browser-pages.yml)

## Build the native game

Download and extract the [source release](https://github.com/dev1niscool/Book-Warfare/releases/latest). After packaging, friends on the same platform can play using a copy of the entire packaged game folder.

- **Windows.** Install Unreal Engine 5.5 and Visual Studio 2022 with the Game development with C++ workload. Double-click **Build-and-Play.cmd** to compile, test, package and launch. For subsequent games, open the packaged **BookWarfare.exe**. [Windows build guide](Docs/Windows.md)
- **Linux.** Extract the UE 5.5 Linux editor, then run `./Build-Linux.sh --engine-root /path/to/UE_5.5 --play`. The launcher compiles, tests and packages the game for Linux. For subsequent games, use the packaged **BookWarfare.sh**. [Linux build guide](Docs/Linux.md)

## Play a 1v1 with a friend

1. Choose **Host 1v1** from the opening menu. Pick a field, such as Tercentenary Theatre or Kirkland Court, and choose **Copy address**.
2. On the same LAN, your friend pastes that address into **Join by address** and selects **Join**. For internet play, share a reachable IPv4 address or DNS name and route UDP port 7777 to the host. A shared virtual LAN also works.
3. Both players see the two seats and choose **Ready**. A three-second countdown starts. Either player can unready before it finishes. Changing the field also clears readiness. The match clock starts once both computers confirm that the campus has loaded.
4. The first book to score ten kills wins. If three minutes elapse, the higher score wins and equal scores draw. After the result, both players return to the room and can ready up for a rematch. If the guest leaves, another friend can take the seat.

**Practice 1v1 with a bot** uses the same room and scoring rules. **Play solo with bots** and **Host team deathmatch** start a six-contestant team match, with bots filling open places. The first team field is Tercentenary Theatre, between Widener Library and Memorial Church.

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

A death resets your streak. Each kill counts equally toward the team score. Team deathmatch ends at 25 kills or after three minutes. The higher kill total wins at the bell and a tie shares honors. In team play, ten seconds of Brain Break precede the next Housing Day field draw. Look for **HOLLIS Hold**, **Lamont Reserve**, and **Annenberg Tray** on the bot roster. [The Harvard references behind the names](Docs/CampusReferences.md)

## The campus

The game uses the continuous Harvard map from the walkthrough. The twelve outdoor fields cover Tercentenary Theatre, Old Yard, seven River House courts and lawns, Radcliffe Quadrangle, Radcliffe Yard and Cambridge Common. Team play keeps the survey loaded between rounds. A duel loads the survey after both players ready up. Cambridge’s street-light inventory places 1,124 poles around the map. The acorn lamps in Harvard Square and hanging teardrops along Memorial Drive use shapes based on the city’s lighting-study photographs. The positions and head counts come from the inventory, while heights and arm angles are estimates. Red brick, limestone, glass and slate use a simplified material palette, and the mesh keeps the authored façade details, gates and rooflines.

![Widener Library and its steps, seen from Tercentenary Theatre](Docs/Images/campus-survey.webp)

*Widener Library at eye level. Blender rendered this view directly from the packed campus geometry and its material palette.*

| What the packaged campus contains | Count |
| --- | ---: |
| Visible triangles | 1,354,321 |
| Collision triangles | 356,491 |
| Spatial tiles | 120 |
| Placed trees | 8,210 |
| Surveyed street-light poles | 1,124 |
| Lamp heads on those poles | 1,221 |
| Registered window positions used by the exporter | 39,109 |
| Source municipal 3D mesh records | 2,739 |

The exporter measured each field against buildings, gate piers, trees, roads and water to place respawning books in clear space. The manifest records the source revision, field coordinates, geometry counts and SHA-256 hash of the packaged survey. [Survey manifest](Content/Campus/Survey.json) · [Data credits and export method](Content/Campus/SOURCES.md) · [Original walkthrough and source atlas](https://github.com/dev1niscool/harvard-simulator/tree/ac999a0fdb13f481cf12efcc0429fded90c7ede3)

## Design and verification

The design study examines Trapstar Games’ two Hood Warfare titles, their official trailers and the separate browser project linked as a reference. The companion study follows five public game projects, including three whose authors describe using AI. Both studies connect a game mechanic to evidence and a playtest. The book models, quills, ink effects and synthesized sounds are original to this game. [Hood Warfare design study](Docs/DesignStudy.md) · [Open-source comparisons](Docs/OpenSourceStudy.md)

Repository checks validate the campus data, compile the portable C++ tests for scoring, address parsing and duel readiness, and scan the checkout with ClamAV. The Windows and Linux build launchers run the project's Unreal automation suite. The packaged multiplayer smoke test exercises team scoring, two human duelists, countdown cancellation, a full room, a replacement guest and bot practice. On Linux, run it with `./Build-Linux.sh --smoke`. The native release still needs a compiled Unreal build and a two-player Unreal playtest. [Verification workflow](.github/workflows/verify.yml) · [Multiplayer test](Scripts/Test-PackagedGame.ps1) · [WorldGuessr lobby references](Docs/DesignStudy.md#inviting-a-friend-in-worldguessr)
