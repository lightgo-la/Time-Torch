"""Generates every Time Torch asset into /Game/TT. Run through Scripts/make_assets.ps1 (UnrealEditor-Cmd, no window)."""
import os
import sys
import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import materials  # noqa: E402
import meshes     # noqa: E402
import audio      # noqa: E402

EAL = unreal.EditorAssetLibrary
ONLY = os.environ.get('TT_ART_ONLY', '')


def main():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/Game'], True)
    parts = ONLY.split(',') if ONLY else ['materials', 'meshes', 'audio']
    for part, folder in (('audio', '/Game/TT/Audio'), ('meshes', '/Game/TT/Meshes'), ('materials', '/Game/TT/Materials')):
        if part in parts and EAL.does_directory_exist(folder):
            EAL.delete_directory(folder)
    if 'materials' in parts:
        materials.build_all('/Game/Characters/Mannequins/Textures')
    if 'meshes' in parts:
        meshes.build_all()
    if 'audio' in parts:
        audio.build_all(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'Audio'))
    unreal.log('TTART done')


main()
