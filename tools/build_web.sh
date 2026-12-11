#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-web"
SITE_DIR="$ROOT_DIR/_site"
BUILD_TYPE="Release"
CLEAN_BUILD=0
SERVE_AFTER=0
SERVE_PORT=8080

while [[ $# -gt 0 ]]; do
    case "$1" in
        --clean)
            CLEAN_BUILD=1
            shift
            ;;
        --debug)
            BUILD_TYPE="RelWithDebInfo"
            shift
            ;;
        --serve)
            SERVE_AFTER=1
            if [[ $# -gt 1 && "$2" =~ ^[0-9]+$ ]]; then
                SERVE_PORT="$2"
                shift
            fi
            shift
            ;;
        -h|--help)
            cat <<'EOF'
Usage: ./tools/build_web.sh [options]

Builds Kathmandu: Broken Meter for WebGL2 (Emscripten) and stages _site/.

Options:
  --clean          Remove build-web/ before configuring (re-fetches Raylib)
  --debug          Build with RelWithDebInfo instead of Release
  --serve [PORT]   Start a local HTTP server for _site/ after building (default: 8080)
  -h, --help       Show this help message
EOF
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
done

# Auto-activate Emscripten SDK if emcmake is not already in PATH
if ! command -v emcmake >/dev/null 2>&1; then
    for candidate in "${EMSDK:-}/emsdk_env.sh" "$HOME/emsdk/emsdk_env.sh" "/opt/emsdk/emsdk_env.sh"; do
        if [[ -n "$candidate" && -f "$candidate" ]]; then
            # shellcheck source=/dev/null
            source "$candidate" >/dev/null 2>&1
            break
        fi
    done
fi

if ! command -v emcmake >/dev/null 2>&1; then
    echo "Error: emcmake not found in PATH. Install/activate Emscripten SDK (emsdk) first." >&2
    exit 1
fi

if [[ "$CLEAN_BUILD" -eq 1 ]]; then
    echo "[WebBuild] Cleaning $BUILD_DIR..."
    rm -rf "$BUILD_DIR"
fi

echo "[WebBuild] Using $(emcc --version | head -n 1)"
echo "[WebBuild] Configuring CMake ($BUILD_TYPE) in $BUILD_DIR..."
emcmake cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$BUILD_TYPE"

JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"
echo "[WebBuild] Building KTMBrokenMeter (WebGL2) with $JOBS jobs..."
cmake --build "$BUILD_DIR" -j"$JOBS"

echo "[WebBuild] Staging static site in $SITE_DIR..."
rm -rf "$SITE_DIR"
mkdir -p "$SITE_DIR"
cp "$BUILD_DIR/KTMBrokenMeter.html" "$SITE_DIR/index.html"
cp "$BUILD_DIR/KTMBrokenMeter.js"   "$SITE_DIR/KTMBrokenMeter.js"
cp "$BUILD_DIR/KTMBrokenMeter.wasm" "$SITE_DIR/KTMBrokenMeter.wasm"
cp "$BUILD_DIR/KTMBrokenMeter.data" "$SITE_DIR/KTMBrokenMeter.data"
touch "$SITE_DIR/.nojekyll"

echo "[WebBuild] Staged bundle sizes:"
ls -lh "$SITE_DIR/index.html" "$SITE_DIR/KTMBrokenMeter.js" "$SITE_DIR/KTMBrokenMeter.wasm" "$SITE_DIR/KTMBrokenMeter.data"

if [[ "$SERVE_AFTER" -eq 1 ]]; then
    echo ""
    echo "[WebBuild] Serving _site/ at http://127.0.0.1:${SERVE_PORT}/  (Ctrl+C to stop)"
    python3 - "$SITE_DIR" "$SERVE_PORT" <<'PY'
import functools
import http.server
import socketserver
import sys

directory = sys.argv[1]
port = int(sys.argv[2])

class WasmHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".wasm": "application/wasm",
        ".js": "application/javascript",
        ".data": "application/octet-stream",
    }
    def end_headers(self):
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

handler = functools.partial(WasmHandler, directory=directory)
socketserver.TCPServer.allow_reuse_address = True
with socketserver.TCPServer(("127.0.0.1", port), handler) as httpd:
    httpd.serve_forever()
PY
fi
