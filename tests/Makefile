# SPDX-License-Identifier: GPL-3.0-or-later
# The tests of the app's and the VSH plugins' code that runs without the console, built with the
# PC's compiler:
#   make test
# The same on a big-endian CPU, like the PS3's, under qemu:
#   make test CROSS=powerpc64-linux-gnu- RUN=qemu-ppc64 JSON_C=<json-c built for it> \
#        MBEDTLS=<mbedTLS built for it> ZLIB=<zlib built for it>

CROSS	?=
RUN	?=
# Where json-c's, mbedTLS's and zlib's include and lib directories are.
JSON_C	?= /usr
MBEDTLS	?= /usr
ZLIB	?= /usr

CXX	:= $(CROSS)g++
CC	:= $(CROSS)gcc
APP_SOURCES	:= sync/SyncState.cpp sync/SaveScanner.cpp sync/Sync.cpp sync/Tar.cpp sync/ParamSfo.cpp \
	   sync/CloudSaves.cpp sync/GameName.cpp sync/SaveArchives.cpp sync/SaveBrowser.cpp \
	   sync/ParamPfd.cpp sync/Resign.cpp sync/SaveProgress.cpp sync/UserSave.cpp json/Json.cpp \
	   console/ReadWholeFile.cpp log/DebugLog.cpp ui/CloudSaveText.cpp console/XRegistry.cpp \
	   xmb/XmbLists.cpp xmb/XmbView.cpp xmb/XmbScripts.cpp xmb/XmbPick.cpp \
	   launcher/LauncherSetup.cpp ui/Notice.cpp launcher/SaveRegisterRequest.cpp \
	   launcher/CancelHintRequest.cpp xmb/XmbCategory.cpp xmb/CategoryFileWriter.cpp \
	   console/FileSafety.cpp app/Uninstall.cpp app/TmpFolder.cpp app/Config.cpp \
	   xmb/SavedDataUtilityRow.cpp image/Png.cpp net/HttpStatus.cpp drive/TrashAnswer.cpp \
	   xmb/XmbWrite.cpp app/UserSignIn.cpp sync/LocalStorage.cpp sync/Md5.cpp \
	   auth/ClientCredentials.cpp auth/PublishedClient.cpp text/Hex.cpp
# The app's code over the system's save API, whose calls only the app's tests stand in for
# (FakeSaveApi.cpp).
SAVE_API_USERS	:= console/ConsoleSaveStore.cpp
# The app's requests to Google, over curl and the sign-in, whose calls only the app's tests stand
# in for (FakeCurl.cpp, FakeSignIn.cpp).
REQUEST_SENDERS	:= auth/AuthorizedSend.cpp auth/AuthorizedQueue.cpp net/HttpClient.cpp \
	   drive/GoogleDrive.cpp
SOURCES	:= $(wildcard *.cpp) \
	   $(addprefix ../source/,$(APP_SOURCES) $(SAVE_API_USERS) $(REQUEST_SENDERS))
# The app's code that needs the C files in ../shared, which only the plugin tests build, and the
# helpers of the app's tests that its tests use.
SHARED_WITH_C	:= xmb/FolderIcons.cpp
PLUGIN_APP	:= TestConsole.cpp ContentDigest.cpp
# include/ goes first: its headers stand in for the console's.
CXXFLAGS	:= -std=c++20 -O1 -g -Wall -Wextra -Iinclude -I../source -I../shared -I$(JSON_C)/include \
	   -I$(MBEDTLS)/include -I$(ZLIB)/include
LDLIBS	:= -L$(JSON_C)/lib -ljson-c -L$(MBEDTLS)/lib -lmbedcrypto -L$(ZLIB)/lib -lz
# qemu runs a static program without the target's libraries.
ifneq ($(CROSS),)
LDFLAGS	:= -static
endif

# The plugins' C files under test, with the C files in ../shared, whose tests are in shared/ here.
# Their own vsh_types.h fits only the console's 32-bit pointers, and a file's own folder comes
# first for its includes, so they are built from a copy in plugin-src/ with plugin/vsh_types.h in
# its place; plugin/include/ stands in for the console's. The app's code is linked in too, for the
# tests of what the app writes and the plugins read, and the other way round.
PLUGIN_C	:= launcher_menu/file_lines.c launcher_menu/save_batch.c \
	   launcher_menu/row_index_record.c common/csu_text.c common/csu_file.c \
	   launcher_menu/heap_address_file.c launcher_menu/batch_ended.c \
	   launcher_menu/batch_ended_rule.c launcher/source/round_files_rule.c \
	   launcher_menu/menu_target.c launcher_menu/menu_rows.c launcher_menu/xmb_view.c \
	   launcher_menu/select_row_texts.c menu/source/local_saves.c launcher_menu/destination.c \
	   launcher_menu/select_made_rows.c launcher_menu/sfo.c launcher_menu/utf8.c \
	   launcher/source/focus_settle.c launcher/source/row_index_find.c \
	   launcher/source/list_file_row_key.c launcher/source/list_files.c \
	   launcher/source/sdu_menu.c launcher/source/group_icon.c \
	   launcher/source/current_lists_rule.c launcher_menu/user_lists.c \
	   launcher/source/launcher_state.c launcher/source/launcher_teardown.c \
	   launcher/source/uninstall_watch.c launcher/source/launcher_loaded_stamp.c \
	   launcher/source/panel_stop_rule.c launcher/source/launcher_flag_rule.c \
	   launcher/source/game_front_rule.c launcher/source/proxy_map_rule.c \
	   launcher/source/proxy_forward_rule.c launcher/source/login_hook_rule.c \
	   launcher/source/item_menu_rule.c \
	   proxy/source/xmb_script.c menu/source/db_row_time.c menu/source/db_field.c \
	   menu/source/app_action.c menu/source/copy_conflict.c ../shared/inflate.c \
	   ../shared/rco_image.c ../shared/dxt5.c menu/source/upload_query.c \
	   menu/source/overwrite_layout.c menu/source/kept_saves_rule.c \
	   menu/source/kept_saves.c menu/source/save_picture_rule.c menu/source/copy_conflict_rule.c \
	   menu/source/copy_place_name_rule.c
# The headers of the folders the modules share (common, launcher_menu, vsh and ../shared), and each
# other file's own.
PLUGIN_HEADERS	:= $(wildcard ../plugin/common/*.h ../plugin/launcher_menu/*.h ../plugin/vsh/*.h \
	   ../shared/*.h) \
	   $(patsubst %.c,../plugin/%.h,$(filter-out common/% launcher_menu/% ../shared/%,$(PLUGIN_C)))
PLUGIN_FLAGS	:= -O1 -g -Wall -Wextra -Iplugin/include -Iplugin-src
# The sanitizers need the PC's own libraries, which a static program under qemu has not.
ifeq ($(CROSS),)
PLUGIN_FLAGS	+= -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

.PHONY: test clean

test: run-tests plugin-tests
	TZ=UTC $(RUN) ./run-tests
	TZ=UTC $(RUN) ./plugin-tests

run-tests: $(SOURCES) $(wildcard *.h ../source/*/*.h)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(SOURCES) $(LDLIBS) -o $@

plugin-tests: $(addprefix ../plugin/,$(PLUGIN_C)) $(PLUGIN_HEADERS) $(wildcard plugin/* shared/*) Check.cpp \
	      Check.h $(PLUGIN_APP) $(addprefix ../source/,$(APP_SOURCES) $(SHARED_WITH_C)) \
	      $(wildcard ../source/*/*.h)
	rm -rf plugin-src
	mkdir plugin-src
	cp $(addprefix ../plugin/,$(PLUGIN_C)) $(PLUGIN_HEADERS) plugin-src/
	cp plugin/vsh_types.h plugin-src/
	cd plugin-src && $(CC) -std=gnu11 $(subst -I,-I../,$(PLUGIN_FLAGS)) -c *.c ../plugin/Fakes.c
	$(CXX) $(CXXFLAGS) $(PLUGIN_FLAGS) $(LDFLAGS) plugin/*.cpp shared/*.cpp Check.cpp $(PLUGIN_APP) \
	       plugin-src/*.o $(addprefix ../source/,$(APP_SOURCES) $(SHARED_WITH_C)) $(LDLIBS) -o $@

clean:
	rm -rf run-tests plugin-tests plugin-src
