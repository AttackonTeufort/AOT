# Go to build dir
cd build

# Create package dir
mkdir -p package/addons/sourcemod/plugins
# mkdir -p package/addons/sourcemod/plugins/disabled
# mkdir -p package/addons/sourcemod/scripting
mkdir -p package/addons/sourcemod/configs
mkdir -p package/addons/sourcemod/gamedata
# mkdir -p package/addons/stripper/maps

# Copy all required stuffs to package
# cp -r addons/sourcemod/plugins/aot.smx package/addons/sourcemod/plugins/disabled
cp -r addons/sourcemod/plugins/aot.smx package/addons/sourcemod/plugins
cp -r ../aot/assets/sourcemod/configs/aot package/addons/sourcemod/configs
cp -r ../aot/assets/sourcemod/configs/stripper package/addons/sourcemod/configs
# cp -r addons/sourcemod/scripting/aot.titan package/addons/sourcemod/scripting
cp -r ../aot/assets/sourcemod/gamedata/tf2.aot.txt package/addons/sourcemod/gamedata
# cp -r ../aot/assets/stripper/maps package/addons/stripper