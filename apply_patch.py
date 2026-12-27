Import("env")
import os, shutil

src_patch = os.path.join(env.subst("$PROJECT_DIR"), "patches", "DoomGlue.cpp")
dst_patch = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "ESP-DOOM", "src", "DoomGlue.cpp")

if os.path.exists(src_patch) and os.path.exists(os.path.dirname(dst_patch)):
    shutil.copyfile(src_patch, dst_patch)

src_isys = os.path.join(env.subst("$PROJECT_DIR"), "patches", "i_system.c")
dst_isys = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "ESP-DOOM", "src", "i_system.c")
if os.path.exists(src_isys) and os.path.exists(os.path.dirname(dst_isys)):
    shutil.copyfile(src_isys, dst_isys)

src_mmenu = os.path.join(env.subst("$PROJECT_DIR"), "patches", "m_menu.c")
dst_mmenu = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "ESP-DOOM", "src", "m_menu.c")
if os.path.exists(src_mmenu) and os.path.exists(os.path.dirname(dst_mmenu)):
    shutil.copyfile(src_mmenu, dst_mmenu)
