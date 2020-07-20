# Get plugin version
MAJOR=$(sed -En '/#define MAJOR\W/p' aot.titan | grep -o '[0-9]*')
MINOR=$(sed -En '/#define MINOR\W/p' aot.titan | grep -o '[0-9]*')
REVISION=$(sed -En '/#define REVISION\W/p' aot.titan | grep -o '[0-9]*')

export PLUGIN_VERSION=$(echo ${MAJOR}.${MINOR}.${REVISION})
echo ::set-env name=PLUGIN_VERSION::$(echo $PLUGIN_VERSION | grep -o '[0-9]*\.[0-9]*\.[0-9]*')

# Get revision
export PLUGIN_BUILD=$(git rev-list --count HEAD)
echo ::set-env name=PLUGIN_BUILD::$PLUGIN_BUILD

# Set revision to aot.titan
sed -i -e 's/#define BUILD.*".*"/#define BUILD "'$PLUGIN_BUILD'"/g' aot.titan