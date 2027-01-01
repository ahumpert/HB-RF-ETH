from subprocess import check_call
import os
import platform

Import("env")

def build_web():
    npm = "npm.cmd" if platform.system() == "Windows" else "npm"
    webui = os.path.join(env.subst("$PROJECT_DIR"), "webui")
    print("Building WebUI...")
    if not os.path.isdir(os.path.join(webui, "node_modules")):
        check_call([npm, "ci"], cwd=webui)
    check_call([npm, "run", "build"], cwd=webui)

build_web()
