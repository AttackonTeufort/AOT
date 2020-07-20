# Create build folder
mkdir build
cd build

# Install SourceMod
wget --input-file=http://sourcemod.net/smdrop/$SM_VERSION/sourcemod-latest-linux
tar -xzf $(cat sourcemod-latest-linux)

# Copy sp and compiler to build dir
cp -r ../include addons/sourcemod/scripting
cp -r ../aot addons/sourcemod/scripting
cp -r ../mvm_helper.sp addons/sourcemod/scripting
cp -r ../aot.titan addons/sourcemod/scripting

cd addons/sourcemod/scripting

# Allow compiler be executed
chmod +x spcomp