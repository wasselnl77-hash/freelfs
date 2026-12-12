---
tags: [source]
---
# src/flfiles/flfiles.c

#source

Component: [[docs/graph/components/flfiles|flfiles]] -- 4435 lines

## Includes

- [[docs/graph/files/flui/flflat.h|src/flui/flflat.h]]
- [[docs/graph/files/flui/flui.h|src/flui/flui.h]]
- [[docs/graph/files/flui/fluserdir.h|src/flui/fluserdir.h]]
- 18 system or external headers (not linked)

## Functions (best effort)

- `child_home`, `msg_clear`, `say`, `join`, `base_name`, `is_text_name`, `sniff_text`, `fmt_size`, `path_exists`, `unique_name`, `valid_name`, `next_free`, `pct_decode`, `mount_unescape`, `job_on_usr1`, `job_send`, `job_progress`, `remove_tree`, `copy_tree`, `move_path`, `mkdir_p`, `pct_encode`, `trash_path`, `ext_of`, `type_of`, `cmp_entry`, `free_entries`, `read_hidden_list`, `is_hidden`, `scan`, `watch_cwd`, `sel_reset`, `set_title`, `load_dir`, `refresh`, `select_name`, `inotify_ready`, `place_add`, `is_dir_path`, `places_load`, `queue`, `count_sel`, `in_trash`, `is_archive_name`, `run_flarchive`, `archive_action`, `data_dirs`, `mime_of_name`, `find_desktop`, `mimeapps_lookup`, `app_for_mime`, `exec_args`, `spawn_desktop`, `open_by_mime`, `open_entry`, `go_history`, `go_up`, `do_copy`, `egg_allows`, `selected_paths`, `free_paths`, `egg_ok_selection`, `job_clean`, `mkdir_parent`, `tree_bytes`, `job_child`, `job_free_items`, `job_free`, `job_done`, `job_line`, `job_end`, `job_ready`, `job_start`, `job_stop`, `keep_both`, `inside_dir`, `request_job`, `clash_answer`, `clash_cancel`, `sel_items`, `restore_items`, `trash_all_items`, `ask_permanent`, `drop_selection`, `hlp_add`, `hlp_free`, `show_msg`, `split_tabs`, `path_in`, `go_home_if`, `drives_rebuild`, `hlp_done`, `hlp_ready`, `hlp_spawn`, `io_error_remount`, `drive_refresh`, `mi_ready`, `tick`, `do_paste`, `open_prompt`, `open_terminal`, `add_choice`, `desk_handles`, `mimeapps_collect`, `apps_for_file`, `mode_str`, `props_fill`, `run_action`, `menu_open`, `draw_menu`, `dialog_frame`, `draw_prompt`, `draw_confirm`, `draw_clash`, `draw_openwith`, `draw_props`, `draw_msg`, `fit_prefix`, `path_fill`, `is_image_name`, `draw_item_icon`, `draw_link_tab`, `draw_cell`, `list_cols`, `draw_row`, `draw_list_header`, `ensure_visible`, `click_select`, `move_cursor`, `mask_input`, `unmask_input`, `typeahead`, `draw_toolbar`, `sidebar_target`, `draw_eject`, `draw_sidebar`, `job_box`, `draw_job`, `uri_encode`, `uri_decode`, `drag_out_end`, `drag_out`, `drop_cb`, `drag_update`, `debug_note`, `draw_status`, `band_start`, `band_end`, `band_update`, `draw_grid`, `draw`, `on_focus`, `main`

See also: [flfiles component](../../components/flfiles.md) · [src/flfiles/flfiles.c](../../../../src/flfiles/flfiles.c)
