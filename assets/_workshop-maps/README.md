# Map files for Workshop maps

The old Attack on Teufort supported these 34 Workshop maps. AOT now ships map
files only for maps built into TF2, so these are not part of the release.

Each file holds one robot spawn point placed by hand, for the version of the
map its name gives (`koth_cascade_rc1a`, not the `koth_cascade` that is in the
game now). None lists a mission, so the map runs the default mission.

The folder is a map pack, laid out like `tf/`. To use it, copy it into a
server's `tf/` folder. To check it:

```txt
bun tools/check-maps.ts assets/_workshop-maps
```
