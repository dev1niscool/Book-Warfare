# The Cambridge campus in Book-Warfare

The game ships a 1.52 km by 2.26 km section of Cambridge, Massachusetts, extending from the Charles River Houses through Harvard Square and Harvard Yard to Cambridge Common and the Radcliffe Quadrangle. Every machine reads the same local survey. The twelve play areas use named outdoor courts, lawns and squares from this map. [Machine-readable counts, SHA-256 and field coordinates](Survey.json)

| Source | What appears in the game |
|---|---|
| City of Cambridge GIS | Photogrammetric building shapes, towers and rooflines from the Cambridge 3D scene layer. The source archive has 2,739 mesh records containing 317,321 triangles and 2,766 active footprint records. The original walkthrough selects the appropriate mesh or footprint and replaces several landmarks with hand-authored forms. [City 3D building downloads](https://www.cambridgema.gov/gis/3d/3ddata/scenelayerpackage) |
| Cambridge streets, sidewalks, parks, water and inventory trees | 5,651 surveyed ground surfaces, 43 open-space polygons, the Charles River channel and 8,210 individually placed trees. The 5,293 source centerline records provide arterial markings and street-clearance checks. Cambridge publishes its GIS data under the Open Data Commons Public Domain Dedication and License 1.0. [City datasets and terms](https://github.com/cambridgegis/cambridgegis_data) |
| Cambridge 2024 urban canopy | 4,225 placed trees carry a measured crown height and radius. Additional trees use inventory diameter and species estimates. The archive removes two former trees from a replacement church ramp and corrects one Kirkland beech location against panorama evidence. [Cambridge canopy metadata](https://www.cambridgema.gov/gis/gisdatadictionary/environmental/environmental_treecanopy2024) · [Tree matching and reference views](https://github.com/dev1niscool/harvard-simulator/blob/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/research/canopy.md) |
| USGS 3D Elevation Program and MassGIS | The walkthrough used the 2021 Massachusetts acquisition to fit roof ridge elevations and ten recognizable raised roof structures. The UE geometry includes those model adjustments. The game’s local package contains the resulting surfaces. [Acquisition and coordinate systems](https://github.com/dev1niscool/harvard-simulator/blob/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/research/lidar-acquisition.md) · [Roof reconstruction and checks](https://github.com/dev1niscool/harvard-simulator/blob/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/research/lidar-roof-reconstruction.md) |
| OpenStreetMap contributors | The walkway and planting layout includes 477 grass polygons and the recorded Tercentenary Theatre path outline. Underlying geographic data © OpenStreetMap contributors, licensed under ODbL 1.0. The linked source and the exporter below provide the machine-readable data and transformations. [Attribution and license](https://www.openstreetmap.org/copyright) · [Lawn source data](https://github.com/dev1niscool/harvard-simulator/blob/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/assets/environment/lawns.json) |
| Harvard walking simulator | Photo-registered Yard façades, Widener’s colonnade and steps, Memorial Church, river-house elevations and towers, Kirkland and the Lampoon, clubhouses, Harvard Square details and Yard gates. Physical sashes use the walkthrough’s wall texture coordinates. Authored material swatches supply the sport’s reduced colour palette. The shared survey stores geometry and colours. The native build also ships the licensed photographic surfaces listed below. The linked archives identify individual reference photographs and credits. [Architecture reference catalogue](https://github.com/dev1niscool/harvard-simulator/tree/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/research) · [Photo sources](https://github.com/dev1niscool/harvard-simulator/tree/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/assets/references) |

## Native architectural surfaces

The Unreal surface stream registers 44 photographic materials from 23 credited photographs to the original vertices of 15,658 triangles. Widener’s carved entrance relief and doors, Memorial Church’s crimson portico banners, the Fogg and Gund elevations, Mather’s stair lights and Currier’s folded entrance windows retain the texture coordinates from their surveyed geometry. The photographic maps were cropped or rectified in the walking simulator, then converted to PNG at up to 1,024 pixels for native builds. Each map retains its individual creator, source, adaptation details and license in the catalogue. Packaged Linux and Windows builds include a readable copy in the Credits folder beside the game launcher. [Photographic credits and licenses](SurfaceSources.json)

The rest of the map uses metric-scale material maps for brick, stone, slate, board-formed concrete, aggregate, paving, asphalt, lawns and water. Their base colour, tangent normals, roughness and occlusion were generated for Book Warfare. Glass and metal have their own specular and roughness response. Dedicated servers read the shared collision survey. [Material generator](../../Tools/build_surface_maps.py) · [Native photographic surface exporter](../../Tools/export_native_surfaces.py)

Both build scripts prepare the Unreal material and texture assets before testing and cooking. Opening the project in Unreal Editor runs the same preparation. The input PNG and FBX files ship with the source checkout, and the resulting game loads cooked assets locally. To check the original mesh and the native surface registration without Unreal, run `python Tools/export_native_surfaces.py --verify`. After changing the pinned source geometry, regenerate this companion with `python Tools/export_native_surfaces.py ../harvard-simulator`.

## Street lights

The City of Cambridge street-light inventory has 1,213 records inside the survey boundary at GIS revision `9a0353813758da85bad9fe43076a9889526817fe`. Book Warfare models the 1,124 poles in three profiles photographed in the city’s lighting study. The other 89 records have a different or unspecified fixture type. A pole’s location, head type and lamp count come from its city record. The native table retains the municipal pole ID beside every row. [Pinned municipal GeoJSON](https://github.com/cambridgegis/cambridgegis_data/blob/9a0353813758da85bad9fe43076a9889526817fe/Infra/Street_Lights/INFRA_StreetLights.geojson)

| Recorded head type | Poles | Lamp heads |
| --- | ---: | ---: |
| Cobrahead | 926 | 935 |
| Acorn | 145 | 233 |
| 1907 teardrop | 53 | 53 |
| **Total** | **1,124** | **1,221** |

The city’s photographs show the cobrahead’s rising silver arm, the cast post and rounded lens used in Harvard Square, and the downward-hanging 1907 teardrop. The game uses original simplified models of those silhouettes. Heights and dimensions are illustrative, and arm directions are estimated from the nearest mapped street. The poles use five batches of instanced geometry without collision or individual light actors. [Cambridge Lighting Study, page 11](https://www.cambridgema.gov/-/media/files/cdd/climate/lightingstudy/lighting_study_2010.pdf#page=11)

The native fixture table ships independently of `Survey.bwm`. To reproduce it, run `python Tools/export_streetlights.py ../harvard-simulator/assets/world.json` with the pinned walkthrough checkout. Add `--check` to compare it with the table in this revision. [Municipal field definitions](https://www.cambridgema.gov/gis/gisdatadictionary/infra/infra_streetlights)

## The playable map

Mather’s tower and low-rise wings occupy separate Cambridge survey records, 513-4 and 513-3. The House photographs establish the pale board-formed concrete, warm aggregate panels, bronze window frames and the brown brick infill on the low wings. The export keeps these as distinct materials. The native survey and browser tiles also preserve the recessed lobbies at Leverett and New Quincy, Currier’s three folded entrance windows, the Eliot clock dials and Lowell’s stepped courtyard terrace. [House-by-House exterior evidence](https://github.com/dev1niscool/harvard-simulator/blob/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/research/house-exterior-audit.html) · [Mather photographs and credits](https://github.com/dev1niscool/harvard-simulator/blob/caeaf6cbbaa25d877d2d555f28ed6e48f637989a/research/mather-house-references.json)

Buildings retain their measured local heights and horizontal positions. Streets, paths and lawns share a level play surface. The lighting, tree silhouettes, painted match circles and palette are original to the game. Street furniture and fine architectural trim have been simplified. Each marked circle has at least one metre of additional clearance from the surveyed building footprints, low blocking architecture, water, road margins and tree trunks. The guarantee describes the ground-level play area.

The coordinate origin is 42.371° N, 71.117° W. East and south are Unreal X and Y. One survey metre equals 100 Unreal centimetres. The packed file contains independently indexed render sections and separate collision sections in spatial tiles. Climate, lighting, leaf shape, pane lighting and camera appearance are artistic choices.

## Verify or rebuild

Verify a checkout using the Python standard library.

```sh
python Tools/export_campus.py --verify
```

The verifier checks the file hash, tile index ranges, tree sizes, certified venue margins, native venue table and complete binary length. To regenerate the data, use the pinned simulator checkout and its existing first-party model builders. The authoring computer needs Node, Python, NumPy, SciPy, Shapely 2.1 or later and Pillow.

```sh
git clone https://github.com/dev1niscool/harvard-simulator.git ../harvard-simulator
git -C ../harvard-simulator checkout caeaf6cbbaa25d877d2d555f28ed6e48f637989a
python Tools/export_campus.py ../harvard-simulator
```

The exporter loads geometry and material swatches from that checkout, converts its spatial coordinates, identifies source-registered sashes, positions the twelve clearings and writes the campus package and native venue table. The UE build stages the checked-in package for offline play.
