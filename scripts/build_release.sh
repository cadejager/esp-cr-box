#!/usr/bin/env bash
# Build both firmware images and assemble the release assets.
# Writes dist/ (GitHub Release assets) and site/ (GitHub Pages site) under the
# repo root. ESPHome command comes from $ESPHOME (default: esphome).
set -euo pipefail

cd "$(dirname "$0")/.."
ESPHOME="${ESPHOME:-esphome}"

VERSION=$(python3 -c "import sys; sys.path.insert(0,'scripts'); from check_version_bump import read_version; print(read_version(open('cr-box-core.yaml').read()))")
echo "Building version $VERSION"

BUILD_DIR=.esphome/build/cr-box/build
rm -rf dist site
mkdir -p dist site/firmware-factory

# Both configs share one build dir, so copy each output right after its compile.
"$ESPHOME" -s cr_fans_source components compile cr-box.yaml
cp "$BUILD_DIR/firmware.ota.bin" "dist/cr-box-v$VERSION.ota.bin"

"$ESPHOME" -s cr_fans_source components compile cr-box-factory.yaml
cp "$BUILD_DIR/firmware.factory.bin" "dist/cr-box-factory-v$VERSION.bin"

cp -r static/. site/
cp "dist/cr-box-factory-v$VERSION.bin" site/firmware-factory/cr-box-factory.bin
cat > site/firmware-factory/manifest.json <<JSON
{"name": "CR-Box", "version": "$VERSION", "new_install_prompt_erase": true,
 "builds": [{"chipFamily": "ESP32-C6", "parts": [{"path": "cr-box-factory.bin", "offset": 0}]}]}
JSON
python3 -m json.tool site/firmware-factory/manifest.json >/dev/null
