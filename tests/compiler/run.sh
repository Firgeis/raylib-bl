#!/bin/sh
set -eu

root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir "$root/consumer"
cp -R src package.blood "$root/"
cp tests/compiler/rejected.blood.fail "$root/consumer/rejected.blood"
echo 'Workspace { members: [".", "consumer"] }' > "$root/workspace.blood"
echo 'Package { name: "smoke", deps: [Dep { name: "raylib", allow_ffi: true }] }' > "$root/consumer/package.blood"

cd "$root"
if blood check --all-errors >rejected.log 2>&1; then
    echo "invalid code was accepted" >&2
    exit 1
fi
expect() {
    grep -q "rejected $1:.*smoke\.$2)" rejected.log || { cat rejected.log >&2; exit 1; }
}
expect linear_not_consumed unfinished
expect live_view nested
expect sealed_field_write bypass
expect sealed_field_read read_raw
expect service_wiring missing_effect
expect moved_read_param present_memory
expect view_escapes escape_memory
expect service_wiring poll
expect service_wiring capture
expect service_wiring draw_with_math
expect service_wiring draw_with_colors
expect linear_not_consumed leaked_image
expect moved_read_param close_borrowed
expect aliased_call_arguments alias_image
expect service_wiring write_image
expect service_wiring random_image
expect live_view close_with_texture
expect live_view close_with_target
expect call_aliases feedback
expect type_mismatch detach
expect service_wiring upload_without_graphics
expect live_view close_with_cube
expect call_aliases held_feedback
expect privacy_violation forge_device
expect live_view close_with_font
expect live_view close_with_default_font
expect type_mismatch detach_font
expect type_mismatch detach_atlas
expect service_wiring read_font
expect service_wiring font_no_graphics
expect service_wiring fps_without_window
expect service_wiring copy_without_clipboard
expect service_wiring resize_without_window
expect live_view resize_inside_frame
expect live_view fullscreen_inside_frame
expect live_view consume_key_inside_frame
expect service_wiring pad_without_input
expect service_wiring touch_without_input
expect service_wiring hold_without_timing
expect service_wiring map_without_diagnostics
expect live_view close_with_sound
expect live_view close_with_music
expect live_view close_with_stream
expect live_view close_with_alias
expect live_view update_with_alias
expect type_mismatch detach_alias
expect service_wiring play_without_output
expect service_wiring read_wave_without_fs
expect live_view close_with_shader
expect live_view close_with_compute
expect live_view close_with_storage
expect aliased_call_arguments storage_self_copy
expect live_view storage_feedback
expect call_aliases image_feedback
expect type_mismatch compute_attachment
expect service_wiring dispatch_without_compute
expect service_wiring draw_with_compute
expect service_wiring storage_without_compute
expect service_wiring dispatch_without_diagnostics
expect live_view stale_uniform
expect live_view stale_compute_uniform
expect live_view stale_compute_bindings
expect view_escapes escape_compute_binding
expect view_escapes save_compute_binding
expect unknown_field rgb_compute_texture
expect live_view read_image_feedback
expect service_wiring shader_no_graphics
expect service_wiring shader_no_fs
expect live_view sampler_feedback
expect service_wiring scene_without_graphics
expect view_escapes escape_scene
expect view_escapes escape_clip
expect linear_not_consumed leak_capture
expect service_wiring controller_without_input
expect privacy_violation forge_scene
expect live_view close_with_mesh
expect service_wiring upload_mesh_without_graphics
expect type_mismatch steal_mesh
expect type_mismatch edit_mesh_view
expect live_view stale_mesh
expect linear_not_consumed leaked_mesh
expect live_view expired_material_shader
expect live_view expired_material_texture
expect live_view expired_material_cube
expect service_wiring save_mesh_without_fs
expect service_wiring billboard_without_graphics
expect live_view close_with_model
expect live_view stale_model
expect type_mismatch edit_model_view
expect type_mismatch steal_model_mesh
expect service_wiring load_model_without_fs
expect service_wiring upload_model_without_graphics
expect type_mismatch steal_animations
expect live_view stale_animations
expect type_mismatch pose_model_view
expect service_wiring pose_without_graphics
expect linear_not_consumed leak_animations
expect service_wiring animations_without_fs
expect live_view pose_mesh_view
expect service_wiring drop_no_input
expect cannot_mutate_immutable_borrow drop_read_only
expect service_wiring record_no_input
expect view_escapes stale_replay
expect cannot_mutate_immutable_borrow change_replay_window
expect service_wiring recording_without_fs
expect sealed_field_write edit_recording
expect cannot_mutate_immutable_borrow present_replay
expect service_wiring raw_without_fs
expect linear_not_consumed leak_loaded_image
expect linear_not_consumed leak_image_animation
expect live_view expired_model_image
expect cannot_mutate_immutable_borrow pad_borrowed_image
expect service_wiring compatibility_without_meshes
echo "Ownership, private operations, desktop and headless capability checks passed."
