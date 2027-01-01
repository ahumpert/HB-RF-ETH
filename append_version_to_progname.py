import os

Import("env")

with open("version.txt") as fp:
    version = fp.readline().strip()
    env.Replace(PROGNAME="firmware_%s" % version.replace(".", "_"))

# ESP-IDF reads version.txt only when CMake configures the project, and
# PlatformIO does not re-run CMake when version.txt changes. Drop the CMake
# cache on a version change, otherwise the image keeps the old app version.
build_dir = env.subst("$BUILD_DIR")
stamp_file = os.path.join(build_dir, "version.stamp")
cmake_cache = os.path.join(build_dir, "CMakeCache.txt")

previous_version = None
if os.path.isfile(stamp_file):
    with open(stamp_file) as fp:
        previous_version = fp.read().strip()

if previous_version != version:
    if os.path.isfile(cmake_cache):
        print("Version changed (%s -> %s), forcing CMake reconfiguration" % (previous_version, version))
        os.remove(cmake_cache)
    os.makedirs(build_dir, exist_ok=True)
    with open(stamp_file, "w") as fp:
        fp.write(version)
