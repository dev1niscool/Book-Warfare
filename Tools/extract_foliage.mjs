// Read the walkthrough's authored branches, bough UVs and urban tree inventory.
// Usage: node Tools/extract_foliage.mjs /path/to/harvard-simulator /tmp/foliage.json
import {readFile, writeFile} from 'node:fs/promises';
import path from 'node:path';
import {fileURLToPath, pathToFileURL} from 'node:url';
const [source, output] = process.argv.slice(2);
if (!source || !output) throw Error('Supply the simulator source and an output JSON path.');
const base = pathToFileURL(path.resolve(source) + '/');
const THREE = await import(new URL('vendor/three.module.min.js',base));
const {treeSize, presentTree, trunkPoint, makeTreeForm} = await import(new URL('src/canopy.js',base));
const {inventoryTreeBase} = await import(new URL('src/pusey-court.js',base));
const world = JSON.parse(await readFile(new URL('assets/world.json',base)));
const names = ['Elm','Compound','Oak','Round','Plane','Small','Conifer','GardenBeech'];
const forms = [];
function geometry(g) {
  const attributes = Object.fromEntries(Object.entries(g.attributes).map(([k,a]) => [k,Array.from(a.array)]));
  return {...attributes,indices:Array.from(g.index.array)};
}
for (const name of names) {
  const garden = name === 'GardenBeech';
  const model = makeTreeForm(THREE,garden ? 'round' : name.toLowerCase(),0,true,garden);
  forms.push({name, stemRadius:model.stemRadius, wood:geometry(model.wood), leaves:geometry(model.leaves)});
}
const trees = [];
for (const [i,record] of world.treeData.entries()) {
  if (!presentTree(record)) continue;
  const [x,z] = trunkPoint(world.trees[i],record);
  const {type} = treeSize(record,i);
  const form = record.id==='H1543914' ? 7 : names.findIndex(s=>s.toLowerCase()===type);
  if (form<0) throw Error(`Unknown tree profile ${type}`);
  trees.push([Math.round(x*100),Math.round(z*100),Math.round(inventoryTreeBase(record)*100),form]);
}
const inventory = Buffer.alloc(8+4*forms.length+11*trees.length);
inventory.write('BWG1');inventory.writeUInt32LE(trees.length,4);
forms.forEach((v,i)=>inventory.writeFloatLE(v.stemRadius,8+4*i));
let offset=8+4*forms.length;
for (const [x,y,z,form] of trees) {
  inventory.writeInt32LE(x,offset);inventory.writeInt32LE(y,offset+4);
  inventory.writeInt16LE(z,offset+8);inventory.writeUInt8(form,offset+10);offset+=11;
}
const project = new URL('../',import.meta.url);
await writeFile(new URL('Content/Campus/FoliageInventory.bwg',project),inventory);
await writeFile(output,JSON.stringify({forms,source:fileURLToPath(base)}));
console.log(`${trees.length} registered tree forms, ${forms.length} mesh profiles`);
