# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
# Builds the Godot side of the sound engine into bin/. From this folder:
#   PYTHONPATH=thirdparty/scons python3 -m SCons arch=arm64 -j12
env = SConscript("thirdparty/godot-cpp/SConstruct")
library = env.SharedLibrary("bin/libsynth{}{}".format(env["suffix"], env["SHLIBSUFFIX"]), source=Glob("godot_ext/*.cpp"))
Default(library)
