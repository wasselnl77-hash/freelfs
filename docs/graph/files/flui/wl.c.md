---
tags: [source]
---
# src/flui/wl.c

#source

Component: [[docs/graph/components/flui|flui]] -- 1967 lines

## Includes

- [[docs/graph/files/flui/internal.h|src/flui/internal.h]]
- [[docs/graph/files/flui/xdg-shell-client-protocol.h|src/flui/xdg-shell-client-protocol.h]]
- 12 system or external headers (not linked)

## Functions (best effort)

- `noop`, `shm_file`, `buffer_release`, `free_buffers`, `ensure_buffers`, `make_cursor`, `set_cursor`, `fl_win_content`, `decorate`, `now_ms`, `blink_fire`, `fl_caret_visible`, `blink_schedule`, `run_pass`, `render`, `fl_wins_relayout`, `fl_win_redraw`, `fl_win_redraw_all`, `fl_win_ui`, `fl_win_app`, `fl_win_surface`, `fl_win_active`, `xs_configure`, `xt_configure`, `xt_close`, `fl_win_new`, `fl_win_map`, `fl_win_hide`, `fl_win_resize`, `fl_win_set_title`, `fl_win_set_dialog`, `fl_win_minimize`, `fl_win_maximize`, `fl_win_destroy`, `reap`, `win_of`, `pointer_enter`, `pointer_leave`, `pointer_motion`, `pointer_button`, `pointer_axis`, `set_default_keymap`, `kbd_keymap`, `fl_app_set_layout`, `kbd_enter`, `kbd_leave`, `cur_mods`, `fl_app_mods`, `deliver_key`, `rep_fire`, `kbd_key`, `kbd_modifiers`, `kbd_repeat`, `seat_caps`, `is_text_mime`, `offer_offer`, `offer_source_actions`, `offer_action`, `dd_data_offer`, `dd_selection`, `read_offer`, `dnd_eval`, `dnd_drop_clear`, `dd_enter`, `dd_motion`, `dd_leave`, `dd_drop`, `fl_win_set_drop`, `dnd_cleanup`, `dnd_finish`, `dsrc_send`, `dsrc_action`, `dsrc_cancelled`, `dsrc_finished`, `dnd_make_icon`, `fl_drag_start`, `fl_dragging`, `src_send`, `src_cancelled`, `fl_clipboard_set`, `fl_clipboard_get`, `out_mode`, `wm_ping`, `minu`, `reg_global`, `fl_app_new`, `fl_app_free`, `fl_app_display`, `fl_app_ppm`, `fl_app_quit`, `fl_app_output_size`, `fl_fd_add`, `fl_fd_remove`, `timer_ready`, `fl_timer_new`, `fl_timer_arm`, `fl_timer_free`, `sweep`, `flush_dirty`, `ppm_write`, `ppm_run`, `fl_app_quitting`, `fl_app_prepare`, `fl_app_dispatch`, `fl_app_run`

See also: [flui component](../../components/flui.md) · [src/flui/wl.c](../../../../src/flui/wl.c)
