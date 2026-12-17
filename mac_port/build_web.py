#!/usr/bin/env python3
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(ROOT)
EMPP = os.environ.get("EMPP", "/tmp/emsdk/upstream/emscripten/em++")

SRCS = [
    "src/main.cpp",
    "src/assets.cpp",
    "src/audio.cpp",
    "src/input.cpp",
    "src/renderer.cpp",
    "src/save.cpp",
    "src/game_map.cpp",
    "src/game_entities.cpp",
    "src/game_screens.cpp",
]

CMD = [
    EMPP,
    "-std=c++17",
    "-O2",
    "-Wall",
    "-Wextra",
    "-s", "USE_SDL=2",
    "-s", "MIN_WEBGL_VERSION=1",
    "-s", "MAX_WEBGL_VERSION=2",
    "-s", "FULL_ES2=1",
    "-s", "ALLOW_MEMORY_GROWTH=1",
    "-s", "INITIAL_MEMORY=67108864",
    "-s", 'EXPORTED_FUNCTIONS=["_main","_HopmonTogglePause","_HopmonVirtualKey","_HopmonReturnToTitle","_HopmonSetSfxVolume"]',
    "-s", 'EXPORTED_RUNTIME_METHODS=["HEAPU8"]',
    "--preload-file", "assets@/assets",
    *SRCS,
    "-o", os.path.join(REPO_ROOT, "hopmon.js"),
]

env = os.environ.copy()
env["EMSDK"] = "/private/tmp/emsdk"
env["EMSDK_NODE"] = "/private/tmp/emsdk/node/24.19.0_64bit/bin/node"
env["EMSDK_PYTHON"] = "/private/tmp/emsdk/python/3.13.3_64bit/bin/python3"
env["PATH"] = (
    "/tmp/emsdk:/tmp/emsdk/upstream/emscripten:"
    "/tmp/emsdk/node/24.19.0_64bit/bin:"
    + env.get("PATH", "")
)

print("Running:", " ".join(CMD))
sys.exit(subprocess.call(CMD, cwd=ROOT, env=env))
