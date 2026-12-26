Import("env")
import os, shutil

src_patch = os.path.join(env.subst("$PROJECT_DIR"), "patches", "DoomGlue.cpp")
dst_patch = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "ESP-DOOM", "src", "DoomGlue.cpp")

if os.path.exists(src_patch) and os.path.exists(os.path.dirname(dst_patch)):
    shutil.copyfile(src_patch, dst_patch)
