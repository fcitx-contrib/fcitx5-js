PREBUILDER_TAG=${PREBUILDER_TAG:-js}

deps=(
  ecm
  iso-codes
  json
  libexpat
  libxkbcommon
  xkeyboard-config
)

EXTRACT_DIR=build/sysroot/usr
mkdir -p $EXTRACT_DIR

for dep in "${deps[@]}"; do
  file=$dep.tar.bz2
  [[ -f cache/$file ]] || curl -fsSLO --output-dir cache https://github.com/fcitx-contrib/fcitx5-prebuilder/releases/download/$PREBUILDER_TAG/$file
  tar xf cache/$file -C $EXTRACT_DIR
done
