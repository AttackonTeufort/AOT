# Map files for old Workshop maps

The old Attack on Teufort had map files for 34 Workshop maps. 13 of them are
for maps on AOT's Workshop list (`site/src/data/workshop-maps.json`) and ship
with the release. These are the other 21: versions the Workshop no longer
serves, or maps that are in TF2 now under another file name.

Each file holds one robot spawn point placed by hand, for the version of the
map its name gives (`koth_cascade_rc1a`, not the `koth_cascade` that is in the
game now). None lists a mission, so the map runs the default mission.

The folder is a map pack, laid out like `tf/`. To use it, copy it into a
server's `tf/` folder. To check it:

```txt
bun tools/check-maps.ts assets/_workshop-maps
```
