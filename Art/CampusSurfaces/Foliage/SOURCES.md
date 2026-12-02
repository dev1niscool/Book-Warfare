# Native tree canopy

Cambridge's tree inventory supplies the species and trunk coordinates for all 8,210 game trees. The companion file checks each root against its native survey record before assigning a crown. The existing survey supplies the height, crown radius and trunk diameter. Some of those dimensions are estimates. The city canopy survey provides measured heights and radii for 4,225 records. [Inventory and canopy methodology](https://github.com/dev1niscool/harvard-simulator/blob/ac999a0fdb13f481cf12efcc0429fded90c7ede3/research/canopy.md) · [Cambridge street trees](https://github.com/cambridgegis/cambridgegis_data/tree/main/Environmental/Trees)

The close meshes use modeled forks and photographed boughs. Seven branching profiles distinguish elms, compound-leaved trees, oaks, rounded broadleaves, plane trees, small flowering trees and conifers. An eighth mesh preserves the low fork of the Kirkland garden beech. Branch paths and individual leaf positions are modeled. Each instance scales the bark at breast height with the native trunk diameter. At distance the renderer uses three fixed crossed crown images and an overhead view. [Canopy mesh source](https://github.com/dev1niscool/harvard-simulator/blob/ac999a0fdb13f481cf12efcc0429fded90c7ede3/src/canopy.js)

The broadleaf samples use three Harvard Gazette photographs, including Charles Mayer’s University Hall and Memorial Church approaches. The three bark samples are *Brown Bark 02* by Rob Tuytel, *Jolcham Oak Bark 01* by Charlotte Baglioni and *Platanus Bark* by Dimitrios Savva. The conifer uses *Fir Tree 01* by Rob Tuytel and Rico Cilliers. The four Poly Haven sources are CC0. The game’s distant crowns are renders of the corresponding tree forms. [Photographs and individual credits](https://github.com/dev1niscool/harvard-simulator/blob/ac999a0fdb13f481cf12efcc0429fded90c7ede3/assets/references/canopy/sources.json) · [Poly Haven license](https://polyhaven.com/license)

The Windows and Linux build scripts import the FBX meshes and PNG textures with Unreal Editor before cooking. Each mesh has a full near model, a simpler intermediate canopy and an eight-triangle distant crown. The near and intermediate levels use the same material slots and silhouette scale. The dedicated server skips all canopy mesh and material loads. The native editor automation test is `BookWarfare.Campus.PhotographicTreeLODs`.

To regenerate the source assets, check out `ac999a0fdb13f481cf12efcc0429fded90c7ede3` of Harvard Simulator beside this project. Run the following from the Book Warfare root with Node.js, Blender 4.3 and Pillow installed.

```sh
node Tools/extract_foliage.mjs ../harvard-simulator /tmp/canopy.json
blender -b --python-exit-code 1 -P Tools/author_foliage.py -- /tmp/canopy.json
blender -b --python-exit-code 1 -P Tools/verify_foliage.py
```

The comparison shows the same three survey sizes, camera and lighting, with the trees spaced apart to show each silhouette. Blender rendered the exported FBX meshes and their textures. [Native canopy asset study](../../../Docs/Images/native-canopy-study.webp)
