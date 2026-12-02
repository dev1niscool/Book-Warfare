"""Prepare assets for interactive opens once editor subsystems and assets are ready."""
import unreal


def prepare_when_ready(_delta_seconds):
    if unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) is None:
        return
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(prepare_handle)
    from prepare_campus_assets import prepare

    prepare()


command_line = unreal.SystemLibrary.get_command_line().lower()
if not any(flag in command_line for flag in ('-run=', '-executepythonscript=', '-unattended')):
    prepare_handle = unreal.register_slate_post_tick_callback(prepare_when_ready)
