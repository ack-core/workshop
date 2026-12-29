import os
import sys
import shutil

binaryRoot = os.path.dirname(os.path.abspath(__file__))
resourcesRoot = os.path.normpath(binaryRoot + "/../resources")
toolsRoot = os.path.normpath(binaryRoot + "/../tools")
gamePalette = os.path.normpath(binaryRoot + "/../game/resources/palette.png")
palette = gamePalette if os.path.exists(gamePalette) else resourcesRoot + "/palette.png"

sys.path.insert(1, toolsRoot)

import gen_meshes
import gen_emitters
import gen_grounds
import gen_prefabs

def main():
    print("Updating engine resources...")
    gen_prefabs.main([resourcesRoot + "/prefabs", resourcesRoot + "/ui"], None, binaryRoot + "/data/prefabs.bin")
    gen_meshes.main(resourcesRoot + "/meshes", binaryRoot + "/data/meshes", 2)
    gen_emitters.main(resourcesRoot + "/emitters", binaryRoot + "/data/emitters")
    gen_grounds.main(resourcesRoot + "/grounds", binaryRoot + "/data/grounds", palette)
    print("Copying raycast dir")
    shutil.copytree(resourcesRoot + "/raycast", binaryRoot + "/data/raycast", dirs_exist_ok = True)
    print("Copying collision dir")
    shutil.copytree(resourcesRoot + "/collision", binaryRoot + "/data/collision", dirs_exist_ok = True)
    print("Copying auxiliary dir")
    shutil.copytree(resourcesRoot + "/auxiliary", binaryRoot + "/data/auxiliary", dirs_exist_ok = True)
    print("Copying missing textures")
    shutil.copytree(resourcesRoot + "/textures", binaryRoot + "/data/textures", dirs_exist_ok = True, copy_function = lambda src, dst: os.path.exists(dst) or shutil.copy2(src, dst))
    print("Finished")

if __name__ == "__main__":
    main()
