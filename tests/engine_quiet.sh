#!/bin/bash
# ONNX Runtime's Linux files have code that reports to Microsoft (see "The AI engine and Microsoft" in README.md). MoleCam turns it off. This checks that.
#   tests/engine_quiet.sh <build folder> <command that uses MoleCam's motion/ code...>
# It reports rarely, so watching for connections is not enough. But it saves a device number and its first report on the disk at once. Look for those.
# On a machine like GitHub's it keeps quiet by itself, so the names that it knows such machines by are hidden from it.
set -euo pipefail
ort=$(cd "$1/onnxruntime" && pwd); shift
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
quiet() { env -u CI -u GITHUB_ACTIONS -u TF_BUILD -u JENKINS_URL -u ORT_DISABLE_TELEMETRY -u XDG_CACHE_HOME HOME="$work/$1" "${@:2}"; }
saved() { find "$work/$1" -path '*.onnxruntime*' -type f; }
mkdir "$work/left-on" "$work/molecam"

# First, left on: if this saves nothing, the check cannot see anything, and proves nothing.
cat > "$work/on.cpp" <<'C'
#include <onnxruntime_cxx_api.h>
int main() { Ort::Env env; }
C
cp "$ort/runtimes/linux-x64/native/libonnxruntime.so" "$work/libonnxruntime.so.1"
g++ -std=c++20 -I"$ort/build/native/include" "$work/on.cpp" "$work/libonnxruntime.so.1" -Wl,-rpath,"$work" -o "$work/on"
quiet left-on "$work/on"
[ -n "$(saved left-on)" ] || { echo 'THE CHECK IS BROKEN: left on, ONNX Runtime saved nothing. Has it changed where, or when?'; exit 1; }
echo 'Left on, ONNX Runtime saves a report, as expected'

quiet molecam "$@"
[ -z "$(saved molecam)" ] || { echo "MoleCam did not keep ONNX Runtime quiet:"; saved molecam; exit 1; }
echo 'In MoleCam, it saves nothing'
