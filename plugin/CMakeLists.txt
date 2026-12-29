# SPDX-License-Identifier: GPL-3.0-or-later
# The VSH plugins: the launcher, which starts Cloud Save Utility for the XMB's rows, shows its
# notifications, registers the saves it downloaded, gives its copy and delete bars the system's
# "Cancel", opens the save menu on Triangle and switches the XMB's list to the view chosen there,
# hooks the Saved Data Utility in the app's Local Storage folder and gives the app's cloud rows and
# game folders the utility's look; the save menu's view with its RCO; and the proxy the XMB's rows
# run through when webMAN MOD does not run them, which hands webMAN's rows on to webMAN's proxy.
# Built with PS3DK:
#   cmake -S plugin -B build/plugin -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE="$PS3DK/cmake/ps3-ppu-toolchain.cmake" [-DCSU_PLUGIN_LOG=ON]
#   cmake --build build/plugin
# which leaves csu_launcher.sprx, csu_menu.sprx, csu_menu.rco and csu_proxy.sprx in build/plugin.
cmake_minimum_required(VERSION 3.20)
project(csu-plugins C ASM)

include(ps3-self)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# A debug build's log, which all three modules append to: CSU_LOG_FILE (csu_plugin_paths.h).
option(CSU_PLUGIN_LOG "Log to /dev_hdd0/tmp/csu/menu.log, for a debug build" OFF)

ps3_prx_stub_library(paf_stub EXPORTS stubs/paf/exports.yml ARCHIVE_NAME paf)
ps3_prx_stub_library(vshtask_stub EXPORTS stubs/vshtask/exports.yml ARCHIVE_NAME vshtask)
ps3_prx_stub_library(allocator_stub EXPORTS stubs/allocator/exports.yml ARCHIVE_NAME allocator)
ps3_prx_stub_library(vshcommon_stub EXPORTS stubs/vshcommon/exports.yml ARCHIVE_NAME vshcommon)
ps3_prx_stub_library(xsetting_stub EXPORTS stubs/xsetting/exports.yml ARCHIVE_NAME xsetting)
ps3_prx_stub_library(vshmain_ext_stub EXPORTS stubs/vshmain_ext/exports.yml ARCHIVE_NAME vshmain_ext)
ps3_prx_stub_library(vshmain_stub EXPORTS stubs/vshmain/exports.yml ARCHIVE_NAME vshmain)
ps3_prx_stub_library(mms_db_stub EXPORTS stubs/mms_db/exports.yml ARCHIVE_NAME mms_db)
ps3_prx_stub_library(x3_stub EXPORTS stubs/x3/exports.yml ARCHIVE_NAME x3)

set(tools "${CMAKE_CURRENT_SOURCE_DIR}/tools")

# A module of the plugin, signed as <name>.sprx. prx-gen's segment is writable and executable,
# which the PS3 does not load; it becomes read-only before make_sprx signs it.
function(csu_sprx target name)
    target_compile_features(${target} PRIVATE c_std_11)
    target_compile_options(${target} PRIVATE -Os -Wall -Wextra)
    target_include_directories(${target} PRIVATE common vsh "${CMAKE_CURRENT_SOURCE_DIR}/../shared")
    target_sources(${target} PRIVATE common/csu_text.c common/csu_file.c)
    if(CSU_PLUGIN_LOG)
        target_compile_definitions(${target} PRIVATE CSU_PLUGIN_LOG=1)
        target_sources(${target} PRIVATE common/csu_log.c)
    endif()
    set(prx "${CMAKE_CURRENT_BINARY_DIR}/${name}.prx")
    set(read_only_prx "${CMAKE_CURRENT_BINARY_DIR}/${name}.ro.prx")
    set(sprx "${CMAKE_CURRENT_BINARY_DIR}/${name}.sprx")
    ps3_add_prx(${target} NAME ${name} VERSION 1.0 OUTPUT_NAME ${name}.prx OUTPUT "${prx}")
    add_custom_command(
        OUTPUT "${sprx}"
        COMMAND "${Python3_EXECUTABLE}" -I "${tools}/read_only_segment.py" "${prx}"
                "${read_only_prx}"
        COMMAND "${PS3_TOOL_make_sprx}" "${read_only_prx}" "${sprx}"
        DEPENDS ${target} "${tools}/read_only_segment.py"
        VERBATIM)
    add_custom_target(${target}-sprx ALL DEPENDS "${sprx}")
endfunction()

# plugin/common holds what all three modules use: the sources csu_sprx builds into each, the names
# and files they agree on, and webMAN's proxy, which the launcher and the proxy both know.
# plugin/vsh declares the interfaces the modules import or call: the VSH's own, and the C functions
# of the system's sysPrxForUser, which every process has; with them the PPU's code words and
# function descriptors the modules read in the VSH's code (ppu_code.h).
# plugin/launcher_menu holds what the launcher and the save menu's view both use: the sources both
# build, listed here, and the state of a batch's pages, which both see (batch_flow.h), with the
# types it is made of. Only the menu runs the code of the rows made and what it reads of a
# PARAM.SFO, so only the menu builds it; the launcher sees their types in the batch's state.
# What one module alone uses is in its own source folder. Both build the menu's target and rows,
# the view kept for the app, the XMB's looks and input around the menu, and the batch's state.
# A file named <name>_rule.c holds the decisions of <name>.c that need no console: functions of
# what <name>.c reads from the VSH or the disk, passed in as values or through a reader. They build
# on the PC too, where tests/Makefile (PLUGIN_C) tests them; <name>.c keeps the calls into the VSH
# and lv2.
set(launcher_menu_sources
    launcher_menu/batch_ended.c
    launcher_menu/batch_ended_rule.c
    launcher_menu/batch_flow.c
    launcher_menu/button_hints.c
    launcher_menu/destination.c
    launcher_menu/dialog_open_file.c
    launcher_menu/explore_command.c
    launcher_menu/explore_entry.c
    launcher_menu/explore_menu_look.c
    launcher_menu/file_lines.c
    launcher_menu/firmware_code_check.c
    launcher_menu/heap_address_file.c
    launcher_menu/layout_metric.c
    launcher_menu/list_dialog.c
    launcher_menu/menu_release.c
    launcher_menu/menu_rows.c
    launcher_menu/menu_target.c
    launcher_menu/option_menu_close.c
    launcher_menu/pad.c
    launcher_menu/paf_surface.c
    launcher_menu/row_index_record.c
    launcher_menu/save_batch.c
    launcher_menu/select_row_info.c
    launcher_menu/select_row_texts.c
    launcher_menu/user_lists.c
    launcher_menu/utf8.c
    launcher_menu/widget_look.c
    launcher_menu/widget_text.c
    launcher_menu/widget_tree.c
    launcher_menu/xmb_backdrop.c
    launcher_menu/xmb_category.c
    launcher_menu/xmb_item_text.c
    launcher_menu/xmb_list.c
    launcher_menu/xmb_state.c
    launcher_menu/xmb_view.c)

add_executable(csu-launcher
    launcher/source/launcher.c
    launcher/source/launcher_state.c
    launcher/source/launcher_teardown.c
    launcher/source/uninstall_watch.c
    launcher/source/launcher_loaded_stamp.c
    launcher/source/panel_stop_rule.c
    launcher/source/launcher_flag.c
    launcher/source/launcher_flag_rule.c
    launcher/source/app_start.c
    launcher/source/app_notices.c
    launcher/source/app_cancel_hint.c
    launcher/source/row_index_find.c
    launcher/source/item_menu.c
    launcher/source/item_menu_rule.c
    launcher/source/xmb_focused_row.c
    launcher/source/menu_view.c
    launcher/source/view_load.c
    launcher/source/option_menu.c
    launcher/source/menu_recovery.c
    launcher/source/explore_query.c
    launcher/source/explore_command_wait.c
    launcher/source/list_files.c
    launcher/source/cobra_map.c
    launcher/source/current_lists.c
    launcher/source/current_lists_rule.c
    launcher/source/login_hook.c
    launcher/source/login_hook_rule.c
    launcher/source/login_hook_entry.S
    launcher/source/list_switch.c
    launcher/source/save_register.c
    launcher/source/content_info.c
    launcher/source/xmb_row_panel.c
    launcher/source/list_file_row_key.c
    launcher/source/option_guide.c
    launcher/source/sdu_hook.c
    launcher/source/sdu_options_hook.c
    launcher/source/xmb_row_look_hook.c
    launcher/source/sdu_refocus.c
    launcher/source/vtable_hook.c
    launcher/source/explore_items.c
    launcher/source/group_icon.c
    launcher/source/sdu_menu.c
    launcher/source/focus_settle.c
    launcher/source/game_front.c
    launcher/source/game_front_rule.c
    launcher/source/proxy_map.c
    launcher/source/proxy_map_rule.c
    launcher/source/proxy_forward.c
    launcher/source/proxy_forward_rule.c
    launcher/source/round_files.c
    launcher/source/round_files_rule.c
    ${launcher_menu_sources})
target_link_libraries(csu-launcher PRIVATE paf_stub vshtask_stub allocator_stub vshcommon_stub
                                            vshmain_ext_stub vshmain_stub xsetting_stub fs_stub
                                            lv2)
target_include_directories(csu-launcher PRIVATE launcher_menu)
csu_sprx(csu-launcher csu_launcher)

add_executable(csu-menu
    menu/source/menu.c
    menu/source/submenu.c
    menu/source/menu_row_labels.c
    menu/source/view_choice.c
    menu/source/save_menu.c
    menu/source/cloud_menu.c
    menu/source/game_menu.c
    menu/source/game_folder_texts.c
    menu/source/local_menu.c
    menu/source/info_page.c
    menu/source/question_dialog.c
    menu/source/delete_page.c
    menu/source/list_page.c
    menu/source/select_page.c
    menu/source/db_row_data.c
    menu/source/db_row_time.c
    launcher_menu/select_made_rows.c
    menu/source/db_field.c
    menu/source/save_query.c
    menu/source/select_tick.c
    menu/source/conflict_tick.c
    menu/source/batch_question.c
    menu/source/batch_tick.c
    menu/source/destination_user.c
    menu/source/destination_page.c
    menu/source/copy_conflict.c
    menu/source/copy_conflict_rule.c
    menu/source/copy_place_name.c
    menu/source/copy_place_name_rule.c
    menu/source/upload_query.c
    menu/source/conflict_page.c
    menu/source/image_surface.c
    ../shared/inflate.c
    ../shared/rco_image.c
    ../shared/dxt5.c
    menu/source/sdu_images.c
    menu/source/overwrite_dialog.c
    menu/source/overwrite_layout.c
    menu/source/save_thumbnail.c
    menu/source/save_picture_rule.c
    menu/source/flow_images.c
    menu/source/batch_menu.c
    menu/source/batch_flow_start.c
    menu/source/app_action.c
    menu/source/menu_finish.c
    menu/source/menu_text.c
    menu/source/kept_saves_rule.c
    menu/source/kept_saves.c
    menu/source/kept_notice.c
    menu/source/check_box.c
    menu/source/local_saves.c
    launcher_menu/sfo.c
    ${launcher_menu_sources})
target_link_libraries(csu-menu PRIVATE paf_stub allocator_stub vshcommon_stub xsetting_stub fs_stub rtc_stub
                                        mms_db_stub x3_stub lv2)
target_include_directories(csu-menu PRIVATE launcher_menu)
csu_sprx(csu-menu csu_menu)

add_executable(csu-proxy
    proxy/source/proxy.c
    proxy/source/xmb_script.c)
target_link_libraries(csu-proxy PRIVATE paf_stub fs_stub lv2)
csu_sprx(csu-proxy csu_proxy)

# The save menu's resource file: its pages (a copy of the system's option menu page, the
# information page, a copy of explore_plugin's, copies of the Saved Data Utility's delete,
# selection and conflict pages, and the empty pages its dialogs open on), and its texts.
set(rco "${CMAKE_CURRENT_BINARY_DIR}/csu_menu.rco")
add_custom_command(
    OUTPUT "${rco}"
    COMMAND "${Python3_EXECUTABLE}" -I "${tools}/rco_build.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/menu/csu_menu.json" "${rco}"
    DEPENDS "${tools}/rco_build.py" "${CMAKE_CURRENT_SOURCE_DIR}/menu/csu_menu.json"
    VERBATIM)
add_custom_target(csu-menu-rco ALL DEPENDS "${rco}")
