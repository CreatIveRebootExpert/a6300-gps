#!/bin/sh
# Fetch the upstream tools and Sony's official updaters, then unpack them.
# Nothing fetched here may be committed. Needs: git, curl, python3.12.
#   tools/bootstrap.sh            a6300 only
#   tools/bootstrap.sh --sibling  also the GPS-equipped HX400V, for comparison
set -eu
cd "$(dirname "$0")/.."

fetch_repo() { # name url commit
    [ -d "third_party/$1" ] || git clone -q "$2" "third_party/$1"
    have=$(git -C "third_party/$1" rev-parse HEAD)
    [ "$have" = "$3" ] || git -C "third_party/$1" checkout -q "$3"
}

fetch_firmware() { # dir file sha256
    dir=firmware/$1 exe=firmware/$1/$2
    mkdir -p "$dir"
    if [ ! -f "$exe" ]; then
        curl -fL -o "$exe.part" \
            "https://support.d-imaging.sony.co.jp/download/IMT/$2?fm=jp"
        mv "$exe.part" "$exe"
    fi
    have=$(shasum -a 256 "$exe" | cut -d' ' -f1)
    [ "$have" = "$3" ] || { echo "checksum mismatch: $exe" >&2; exit 1; }
    [ -f "$dir/firmware.dat" ] || .venv/bin/python tools/carve_dat.py "$exe" "$dir/firmware.dat"
    [ -d "$dir/out/firmware.tar_unpacked" ] ||
        .venv/bin/python third_party/fwtool.py/fwtool.py unpack -f "$dir/firmware.dat" -o "$dir/out"
    echo "$1: ready"
}

mkdir -p third_party
fetch_repo fwtool.py https://github.com/ma1co/fwtool.py.git cdba742b73eed5981480c326aeb30033aabf0223
fetch_repo Sony-PMCA-RE https://github.com/ma1co/Sony-PMCA-RE.git a82f5baaa8e9c3d9f28f94699e860fb2e48cc8e0
fetch_repo OpenMemories-Framework https://github.com/ma1co/OpenMemories-Framework.git f8df3504d8684433a331ee869e64f67cc8be9730

[ -d .venv ] || python3.12 -m venv .venv
.venv/bin/python -c 'import Cryptodome, yaml, elftools, capstone' 2>/dev/null ||
    .venv/bin/python -m pip install -q pycryptodomex pyyaml pyelftools capstone

fetch_firmware ilce6300 Update_ILCE6300V201.exe 0677b93f7ba550bd33c9c8732b20fb3d3302c14e943436f22b60ae8264188942
if [ "${1:-}" = --sibling ]; then
    fetch_firmware hx400v Update_DSCHX400VV210.exe cfc01b406cb525f86d3c608c8edaae4ad8ef586f0163a7c5c7391b5d10faeb2d
fi
