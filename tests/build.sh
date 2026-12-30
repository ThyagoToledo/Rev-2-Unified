#!/bin/sh
# Build the offline tests and the headless bot (native 64-bit Windows, workspace Zig) into build/.
#   sh tests/build.sh          builds test_proto.exe test_session.exe test_steam.exe test_lobby.exe test_ach.exe test_glue.exe coop_bot.exe  (also test_bgl.exe, test_radio.exe, test_pad.exe)
#   ZIG / ENET may hold spaces (a workspace folder such as "D:\My Mods"): every path is quoted, the ENet sources are a positional list ("$@").
#   The defaults fit mod\tests and a worktree one level deeper (work\wt-*\tests).
set -e
cd "$(dirname "$0")"
for t in ../../../../tools ../../../../../tools; do
    [ -z "${ZIG:-}" ] && [ -f "$t/zig/zig-x86_64-windows-0.16.0/zig.exe" ] && ZIG="$t/zig/zig-x86_64-windows-0.16.0/zig.exe"
    [ -z "${ENET:-}" ] && [ -d "$t/enet/enet-1.3.18" ] && ENET="$t/enet/enet-1.3.18"
done
ZIG="${ZIG:-../../../../tools/zig/zig-x86_64-windows-0.16.0/zig.exe}"
ENET="${ENET:-../../../../tools/enet/enet-1.3.18}"
TARGET="${TARGET:-x86_64-windows-gnu}"
mkdir -p build
set -- "$ENET/callbacks.c" "$ENET/compress.c" "$ENET/host.c" "$ENET/list.c" "$ENET/packet.c" "$ENET/peer.c" "$ENET/protocol.c" "$ENET/win32.c"
CF="-target $TARGET -O1 -g -Wall -Wno-unused-function -DWIN32"
"$ZIG" cc $CF -o build/test_proto.exe test_proto.c ../native/coop_proto.c
# the lantern's aim point (playtest 2026-12-29): built without the 'A' tail the checks have to fail
"$ZIG" cc $CF -DCP_MODEL_BEFORE_AIMPT -o build/test_proto_preaimpt.exe test_proto.c ../native/coop_proto.c
if ./build/test_proto_preaimpt.exe > build/test_proto_preaimpt.txt; then echo "FAIL: test_proto passes on the model before the lantern aim point"; exit 1; fi
"$ZIG" cc $CF -I"$ENET/include" -o build/test_session.exe test_session.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
# steamgap (notes\steamgap.md, Steam run M3 2026-11-08: gap=1384 with 99 % received): the guest's game loop away while its network thread receives. The suite must
# pass, and built as the transport + session before the fix (every expired state counted as a gap, no log line) it has to fail
if ./build/test_session.exe > build/test_session.txt; then tail -1 build/test_session.txt; else grep "^FAIL" build/test_session.txt; tail -1 build/test_session.txt; echo "FAIL: test_session"; exit 1; fi
"$ZIG" cc $CF -DR2_MODEL_BEFORE_STEAMGAP -I"$ENET/include" -o build/test_session_pregap.exe test_session.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
if ./build/test_session_pregap.exe > build/test_session_pregap.txt; then echo "FAIL: test_session passes on the model before the steamgap fix"; exit 1; fi
# the partner's position jumped back and forth (playtest of 0.4.x, native/glide_logic.h); built with the straight run past the newest sample and the fixed delay the checks have to fail
"$ZIG" cc $CF -DGL_MODEL_BEFORE -I"$ENET/include" -o build/test_session_preglide.exe test_session.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
if ./build/test_session_preglide.exe > build/test_session_preglide.txt; then echo "FAIL: test_session passes on the model before the position smoothing"; exit 1; fi
"$ZIG" cc $CF -DCP_MODEL_BEFORE_AIMPT -I"$ENET/include" -o build/test_session_preaimpt.exe test_session.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
if ./build/test_session_preaimpt.exe > build/test_session_preaimpt.txt; then echo "FAIL: test_session passes on the model before the lantern aim point"; exit 1; fi
"$ZIG" cc $CF -DCS_MODEL_BEFORE_FOLLOW -I"$ENET/include" -o build/test_session_prefollow.exe test_session.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
if ./build/test_session_prefollow.exe > build/test_session_prefollow.txt; then echo "FAIL: test_session passes when nobody answers an epoch announced during the wait"; exit 1; fi
# enemy batches (native/wrec_prio.h): without the repeats of a change the checks have to fail
"$ZIG" cc $CF -o build/test_wrec_prio.exe test_wrec_prio.c
if ./build/test_wrec_prio.exe > build/test_wrec_prio.txt; then tail -1 build/test_wrec_prio.txt; else grep "^FAIL" build/test_wrec_prio.txt; echo "FAIL: test_wrec_prio"; exit 1; fi
"$ZIG" cc $CF -DWREC_MODEL_BEFORE_REPEAT -o build/test_wrec_prio_pre.exe test_wrec_prio.c
if ./build/test_wrec_prio_pre.exe > build/test_wrec_prio_pre.txt; then echo "FAIL: test_wrec_prio passes on the model before the repeats"; exit 1; fi
# the queue of the world events (evq.h) and the glide of the enemies (wrec_glide.h): each check has to fail on the model before it
"$ZIG" cc $CF -o build/test_evq.exe test_evq.c
if ./build/test_evq.exe > build/test_evq.txt; then tail -1 build/test_evq.txt; else grep "^FAIL" build/test_evq.txt; echo "FAIL: test_evq"; exit 1; fi
"$ZIG" cc $CF -DEVQ_MODEL_BEFORE -o build/test_evq_pre.exe test_evq.c
if ./build/test_evq_pre.exe > build/test_evq_pre.txt; then echo "FAIL: test_evq passes on the model with 32 places"; exit 1; fi
"$ZIG" cc $CF -o build/test_wrec_glide.exe test_wrec_glide.c
if ./build/test_wrec_glide.exe > build/test_wrec_glide.txt; then tail -1 build/test_wrec_glide.txt; else grep "^FAIL" build/test_wrec_glide.txt; echo "FAIL: test_wrec_glide"; exit 1; fi
"$ZIG" cc $CF -DWG_MODEL_BEFORE -o build/test_wrec_glide_pre.exe test_wrec_glide.c
if ./build/test_wrec_glide_pre.exe > build/test_wrec_glide_pre.txt; then echo "FAIL: test_wrec_glide passes on the model with the fixed glide"; exit 1; fi
"$ZIG" cc $CF -o build/test_steam_rel.exe test_steam_rel.c
if ./build/test_steam_rel.exe > build/test_steam_rel.txt; then tail -1 build/test_steam_rel.txt; else grep "^FAIL" build/test_steam_rel.txt; echo "FAIL: test_steam_rel"; exit 1; fi
"$ZIG" cc $CF -o build/test_glide.exe test_glide.c
if ./build/test_glide.exe > build/test_glide.txt; then tail -1 build/test_glide.txt; else grep "^FAIL" build/test_glide.txt; echo "FAIL: test_glide"; exit 1; fi
"$ZIG" cc $CF -DGL_MODEL_BEFORE -o build/test_glide_pre.exe test_glide.c
if ./build/test_glide_pre.exe > build/test_glide_pre.txt; then echo "FAIL: test_glide passes on the model before the position smoothing"; exit 1; fi
"$ZIG" cc $CF -DGL_MODEL_BEFORE_GAP -o build/test_glide_pregap.exe test_glide.c
if ./build/test_glide_pregap.exe > build/test_glide_pregap.txt; then echo "FAIL: test_glide passes on the model before the narrow gap"; exit 1; fi
"$ZIG" cc $CF -DGL_MODEL_BEFORE_WINDOW -o build/test_glide_prewin.exe test_glide.c
if ./build/test_glide_prewin.exe > build/test_glide_prewin.txt; then echo "FAIL: test_glide passes on the model before the recent clock offset"; exit 1; fi
"$ZIG" cc $CF -I"$ENET/include" -o build/test_steam.exe test_steam.c steam_mock.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
# steamgap over the Steam backend (mock universe): the same pattern through the Steam receive loop; the suite must pass and the pre-fix model must fail
if ./build/test_steam.exe > build/test_steam.txt; then tail -1 build/test_steam.txt; else grep "^FAIL" build/test_steam.txt; tail -1 build/test_steam.txt; echo "FAIL: test_steam"; exit 1; fi
"$ZIG" cc $CF -DR2_MODEL_BEFORE_STEAMGAP -I"$ENET/include" -o build/test_steam_pregap.exe test_steam.c steam_mock.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
"$ZIG" cc $CF -DCST_MODEL_BEFORE_RESUME -I"$ENET/include" -o build/test_steam_preresume.exe test_steam.c steam_mock.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
if ./build/test_steam_preresume.exe > build/test_steam_preresume.txt; then echo "FAIL: test_steam passes on the model that loses the events of a renewed session"; exit 1; fi
if ./build/test_steam_pregap.exe > build/test_steam_pregap.txt; then echo "FAIL: test_steam passes on the model before the steamgap fix"; exit 1; fi
"$ZIG" cc $CF -I"$ENET/include" -o build/coop_bot.exe coop_bot.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
"$ZIG" cc $CF -I"$ENET/include" -o build/test_lobby.exe test_lobby.c ../native/lobby.c ../native/lobby_text.c ../native/coop_proto.c ../native/coop_net.c ../native/coop_steam.c ../native/coop_steam_real.c ../native/coop_session.c "$@" -lws2_32 -lwinmm
"$ZIG" cc $CF -o build/test_ach.exe test_ach.c
"$ZIG" cc $CF -o build/test_glue.exe test_glue.c
# playtest 2026-12-28: a request made only once (uSm1871 press down) is created on the client; built as the logic before it the checks have to fail
"$ZIG" cc $CF -DGLUE_MODEL_BEFORE_ONESHOT -o build/test_glue_preoneshot.exe test_glue.c
if ./build/test_glue_preoneshot.exe > build/test_glue_preoneshot.txt; then echo "FAIL: test_glue passes on the model before the one-shot request rule"; exit 1; fi
# playtest 2026-12-28: a zombie that grabbed before made the watcher cut a door's scripted hold; built as the logic before it the checks have to fail
"$ZIG" cc $CF -DGLUE_MODEL_BEFORE_HOLD_CHAIN -o build/test_glue_prechain.exe test_glue.c
if ./build/test_glue_prechain.exe > build/test_glue_prechain.txt; then echo "FAIL: test_glue passes on the model before the hold chain rule"; exit 1; fi
# playtest 2026-12-29: the coop flag off with both joined froze the pair in the role set-up; built as the logic before it the checks have to fail
"$ZIG" cc $CF -DGLUE_MODEL_BEFORE_REPAIR -o build/test_glue_prerepair.exe test_glue.c
if ./build/test_glue_prerepair.exe > build/test_glue_prerepair.txt; then echo "FAIL: test_glue passes on the model before the coop flag repair"; exit 1; fi
"$ZIG" cc $CF -o build/test_bgl.exe test_bgl.c
if ./build/test_bgl.exe > build/test_bgl.txt; then tail -1 build/test_bgl.txt; else cat build/test_bgl.txt; echo "FAIL: test_bgl"; exit 1; fi
"$ZIG" cc $CF -DBGL_MODEL_BEFORE_ORDER -o build/test_bgl_preorder.exe test_bgl.c
if ./build/test_bgl_preorder.exe > build/test_bgl_preorder.txt; then echo "FAIL: test_bgl passes with the block asked for before its stage"; exit 1; fi
# 0.3.7 cabinet hand-over (issue #4): the second press reaches the other PC; the 0.3.6 model (nothing sent) must fail
"$ZIG" cc $CF -o build/test_raise2.exe test_raise2.c
if ./build/test_raise2.exe > build/test_raise2.txt; then tail -1 build/test_raise2.txt; else grep "^FAIL" build/test_raise2.txt; echo "FAIL: test_raise2"; exit 1; fi
"$ZIG" cc $CF -DR2R_MODEL_BEFORE_037 -o build/test_raise2_pre037.exe test_raise2.c
if ./build/test_raise2_pre037.exe > build/test_raise2_pre037.txt; then echo "FAIL: test_raise2 passes on the 0.3.6 model"; exit 1; fi
# the cabinet's third press (playtest 2026-12-28): built as the logic before it the checks have to fail
"$ZIG" cc $CF -DR2R_MODEL_BEFORE_END -o build/test_raise2_preend.exe test_raise2.c
if ./build/test_raise2_preend.exe > build/test_raise2_preend.txt; then echo "FAIL: test_raise2 passes on the model without the third press"; exit 1; fi
"$ZIG" cc $CF -o build/test_objsync.exe test_objsync.c
# the object sync checks (stage 10) must describe what release-020 did NOT do: built as the model of release-020 they have to fail
"$ZIG" cc $CF -DOS_MODEL_RELEASE020 -o build/test_objsync_r020.exe test_objsync.c
if ./build/test_objsync_r020.exe > build/test_objsync_r020.txt; then echo "FAIL: test_objsync passes on the release-020 model (the checks do not discriminate)"; exit 1; fi
# playtest 2026-12-29 22:23:56: viewport 1 kept the partner's camera after a scene on Claire's PC
"$ZIG" cc $CF -DOS_MODEL_BEFORE_VIEW_SECOND -o build/test_objsync_preview2.exe test_objsync.c
if ./build/test_objsync_preview2.exe > build/test_objsync_preview2.txt; then echo "FAIL: test_objsync passes on the model before the viewport 1 rule"; exit 1; fi
# the echo rule of the pair run osPB (2026-11-07 07:22:56): built as the logic before it the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_OSPB -o build/test_objsync_preospb.exe test_objsync.c
if ./build/test_objsync_preospb.exe > build/test_objsync_preospb.txt; then echo "FAIL: test_objsync passes on the model before the osPB echo rule"; exit 1; fi
# the finale helicopters of stage 454 (live allepP20): never mirrored; built as the logic before the rule the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_HELI -o build/test_objsync_preheli.exe test_objsync.c
if ./build/test_objsync_preheli.exe > build/test_objsync_preheli.txt; then echo "FAIL: test_objsync passes on the model before the helicopter rule"; exit 1; fi
# the enemy records' window (live allepP28: the 13th and 14th enemy of stage 351 never had a record): the suite must pass, the model before the window must fail
"$ZIG" cc $CF -o build/test_wrec.exe test_wrec.c
if ./build/test_wrec.exe > build/test_wrec.txt; then tail -1 build/test_wrec.txt; else grep "^FAIL" build/test_wrec.txt; echo "FAIL: test_wrec"; exit 1; fi
"$ZIG" cc $CF -DWREC_MODEL_BEFORE_ROT -o build/test_wrec_prerot.exe test_wrec.c
if ./build/test_wrec_prerot.exe > build/test_wrec_prerot.txt; then echo "FAIL: test_wrec passes on the model before the record window"; exit 1; fi
# 0.3.1 R2: up to 128 live enemies, up to 4 batches a tick while more than 12 live (notes/fix031-plan.md); built as 0.3.0 (48 at most, one batch) the checks have to fail
"$ZIG" cc $CF -DWREC_MODEL_BEFORE_031 -o build/test_wrec_pre031.exe test_wrec.c
if ./build/test_wrec_pre031.exe > build/test_wrec_pre031.txt; then echo "FAIL: test_wrec passes on the model of 0.3.0 (one batch a tick, 48 enemies)"; exit 1; fi
# the carried box of the pair run wpB3c (2026-11-07 22:40): its relative +0x40 went out as a world position; built as the logic before the fix the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_WPB3C -o build/test_objsync_prewpb3c.exe test_objsync.c
if ./build/test_objsync_prewpb3c.exe > build/test_objsync_prewpb3c.txt; then echo "FAIL: test_objsync passes on the model before the wpB3c carry rule"; exit 1; fi
# the put-down of the pair run wpB3d (2026-11-07 23:13 / 23:21): the box keeps its carrier as actor; built as the logic before the attach rule the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_WPB3D -o build/test_objsync_prewpb3d.exe test_objsync.c
if ./build/test_objsync_prewpb3d.exe > build/test_objsync_prewpb3d.txt; then echo "FAIL: test_objsync passes on the model before the wpB3d put-down rule"; exit 1; fi
# 0.3.2 (pair run g032g4g): a lever pull replayed by a bare ChangeAction crashed the partner (uSm1840 / uSmLeverOnOff); built with every lever as a plain set model the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_LEVER -o build/test_objsync_prelever.exe test_objsync.c
if ./build/test_objsync_prelever.exe > build/test_objsync_prelever.txt; then echo "FAIL: test_objsync passes on the model before the lever rule"; exit 1; fi
# 0.3.2 audit: the plank board and the drilled rock (their breaking steps read the operating character with no null check); built with both plain the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_OPS -o build/test_objsync_preops.exe test_objsync.c
if ./build/test_objsync_preops.exe > build/test_objsync_preops.txt; then echo "FAIL: test_objsync passes on the model before the board / rock rule"; exit 1; fi
# 0.3.6 (issues #2 / #3, real logs of issue #1): the weapon bench uSmRemodelTable is never mirrored (a bare ChangeAction has no user: AV exe+2fcdb0 on the guest); built as a plain set model the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_REMODEL -o build/test_objsync_preremodel.exe test_objsync.c
if ./build/test_objsync_preremodel.exe > build/test_objsync_preremodel.txt; then echo "FAIL: test_objsync passes on the model before the weapon bench rule"; exit 1; fi
# playtest 2026-12-28: a door opened by hand is replayed by its action class; built as the class + action list alone the checks have to fail
"$ZIG" cc $CF -DOS_MODEL_BEFORE_ACTCLASS -o build/test_objsync_preactclass.exe test_objsync.c
if ./build/test_objsync_preactclass.exe > build/test_objsync_preactclass.txt; then echo "FAIL: test_objsync passes on the model before the action class rule"; exit 1; fi
# 0.2.1 coopsave (native/coopsave_logic.h): a co-op game uses its own save; the solo save (Steam's DATA0.DAT) is never written by it. Built as the 0.2.0 model
# (no routing: the co-op checkpoints go into the solo save) the checks have to fail
"$ZIG" cc $CF -o build/test_coopsave.exe test_coopsave.c
if ./build/test_coopsave.exe > build/test_coopsave.txt; then tail -1 build/test_coopsave.txt; else grep "^FAIL" build/test_coopsave.txt; echo "FAIL: test_coopsave"; exit 1; fi
"$ZIG" cc $CF -DCPS_MODEL_BEFORE -o build/test_coopsave_pre.exe test_coopsave.c
if ./build/test_coopsave_pre.exe > build/test_coopsave_pre.txt; then echo "FAIL: test_coopsave passes on the 0.2.0 model (the co-op game writes the solo save there)"; exit 1; fi
# earlier copies of the co-op save (native/coopsave_copies.inc), in a folder under %TEMP%; built without the copies the checks have to fail
"$ZIG" cc $CF -o build/test_coopsave_copies.exe test_coopsave_copies.c
if ./build/test_coopsave_copies.exe > build/test_coopsave_copies.txt; then tail -1 build/test_coopsave_copies.txt; else grep "^FAIL" build/test_coopsave_copies.txt; echo "FAIL: test_coopsave_copies"; exit 1; fi
"$ZIG" cc $CF -DCOOPSAVE_MODEL_BEFORE_COPIES -o build/test_coopsave_copies_pre.exe test_coopsave_copies.c
if ./build/test_coopsave_copies_pre.exe > build/test_coopsave_copies_pre.txt; then echo "FAIL: test_coopsave_copies passes without the earlier copies"; exit 1; fi
# 0.3.1 C1: Continue for every episode and half of the room (Episode 1 exactly as before); built with the 0.3.0 rule (Episode 1 only) the checks have to fail
"$ZIG" cc $CF -DCPS_MODEL_BEFORE_031 -o build/test_coopsave_pre031.exe test_coopsave.c
if ./build/test_coopsave_pre031.exe > build/test_coopsave_pre031.txt; then echo "FAIL: test_coopsave passes on the 0.3.0 rule (Continue for Episode 1 only)"; exit 1; fi
# fix032 (pair runs g032b / g032d, 2026-11-13): the replayed pick-up passes the receiver's OWN object id (AddItem's flag removes the object with that id); built as 0.3.1 (the sender's flag as it came) the checks have to fail
# Moira firearms (native/moiraguns_logic.h): built as today (never armed) and with the stock slot 1 rule (aim leaves the flashlight) the checks have to fail
"$ZIG" cc $CF -o build/test_moiraguns.exe test_moiraguns.c
if ./build/test_moiraguns.exe > build/test_moiraguns.txt; then tail -1 build/test_moiraguns.txt; else grep "^FAIL" build/test_moiraguns.txt; echo "FAIL: test_moiraguns"; exit 1; fi
for m in ARMED LIGHT OFFLINE CYCLE KEEP DIRECT WHEEL RESTORE STARTER ZKEY SWITCH; do
    "$ZIG" cc $CF -DMG_MODEL_BEFORE_$m -o build/test_moiraguns_pre.exe test_moiraguns.c
    if ./build/test_moiraguns_pre.exe > build/test_moiraguns_pre.txt; then echo "FAIL: test_moiraguns passes on the model before $m"; exit 1; fi
done
# Natalia firearms (native/natguns_logic.h): with only Moira armed, with the stock bonus answer and with the second key as the brick alone the checks have to fail
"$ZIG" cc $CF -o build/test_natguns.exe test_natguns.c
if ./build/test_natguns.exe > build/test_natguns.txt; then tail -1 build/test_natguns.txt; else grep "^FAIL" build/test_natguns.txt; echo "FAIL: test_natguns"; exit 1; fi
for m in ARMED KEEP KEY2; do
    "$ZIG" cc $CF -DNG_MODEL_BEFORE_$m -o build/test_natguns_pre.exe test_natguns.c
    if ./build/test_natguns_pre.exe > build/test_natguns_pre.txt; then echo "FAIL: test_natguns passes on the model before $m"; exit 1; fi
done
# weapon bench of the support characters (native/bench_logic.h): with the stock refusal and with the stock pause the checks have to fail
"$ZIG" cc $CF -o build/test_bench.exe test_bench.c
if ./build/test_bench.exe > build/test_bench.txt; then tail -1 build/test_bench.txt; else grep "^FAIL" build/test_bench.txt; echo "FAIL: test_bench"; exit 1; fi
for m in USE PAUSE; do
    "$ZIG" cc $CF -DBN_MODEL_BEFORE_$m -o build/test_bench_pre.exe test_bench.c
    if ./build/test_bench_pre.exe > build/test_bench_pre.txt; then echo "FAIL: test_bench passes on the model before $m"; exit 1; fi
done
"$ZIG" cc $CF -o build/test_features.exe test_features.c
if ./build/test_features.exe ../tools/rev2-unified.ini > build/test_features.txt; then tail -1 build/test_features.txt; else grep "^FAIL" build/test_features.txt; echo "FAIL: test_features"; exit 1; fi
"$ZIG" cc $CF -DFT_MODEL_BEFORE_HEAL -o build/test_features_pre.exe test_features.c
if ./build/test_features_pre.exe ../tools/rev2-unified.ini > build/test_features_pre.txt; then echo "FAIL: test_features passes on the model before support_healing"; exit 1; fi
"$ZIG" cc $CF -o build/test_loot.exe test_loot.c
if ./build/test_loot.exe > build/test_loot.txt; then tail -1 build/test_loot.txt; else grep "^FAIL" build/test_loot.txt; echo "FAIL: test_loot"; exit 1; fi
"$ZIG" cc $CF -DLT_MODEL_BEFORE_SHARE -o build/test_loot_pre.exe test_loot.c
if ./build/test_loot_pre.exe > build/test_loot_pre.txt; then echo "FAIL: test_loot passes on the 0.3.9 model (no kept list, no direct give)"; exit 1; fi
"$ZIG" cc $CF -DLT_MODEL_BEFORE_OFFLINE_COPY -o build/test_loot_pre.exe test_loot.c
if ./build/test_loot_pre.exe > build/test_loot_pre.txt; then echo "FAIL: test_loot passes with no offline copy of the pickups"; exit 1; fi
"$ZIG" cc $CF -DLT_MODEL_BEFORE_OWN_DROP -o build/test_loot_pre.exe test_loot.c
if ./build/test_loot_pre.exe > build/test_loot_pre.txt; then echo "FAIL: test_loot passes when only the breaking player gets a drop"; exit 1; fi
"$ZIG" cc $CF -DLT_MODEL_BEFORE_BOX_ITEM -o build/test_loot_pre.exe test_loot.c
if ./build/test_loot_pre.exe > build/test_loot_pre.txt; then echo "FAIL: test_loot passes when the amount of a box is read as its item"; exit 1; fi
"$ZIG" cc $CF -o build/test_hitch.exe test_hitch.c
if ./build/test_hitch.exe > build/test_hitch.txt; then tail -1 build/test_hitch.txt; else grep "^FAIL" build/test_hitch.txt; echo "FAIL: test_hitch"; exit 1; fi
"$ZIG" cc $CF -o build/test_pickup.exe test_pickup.c
if ./build/test_pickup.exe > build/test_pickup.txt; then tail -1 build/test_pickup.txt; else grep "^FAIL" build/test_pickup.txt; echo "FAIL: test_pickup"; exit 1; fi
"$ZIG" cc $CF -DPK_MODEL_BEFORE_G032 -o build/test_pickup_pre.exe test_pickup.c
if ./build/test_pickup_pre.exe > build/test_pickup_pre.txt; then echo "FAIL: test_pickup passes on the model of 0.3.1 (the sender's flag unchanged)"; exit 1; fi
# 0.3.2 final regression (r032fs): a GRANT for this PC's own human waits while an in-engine scene plays here and 2 s after (its own story grants it with the stock equip); built as
# the rule before (the GRANT at once: the guest's Moira ended the knife table scene with the light in her bag but not in her hand) the checks have to fail
"$ZIG" cc $CF -DPK_MODEL_BEFORE_GRANTHOLD -o build/test_pickup_pregrant.exe test_pickup.c
if ./build/test_pickup_pregrant.exe > build/test_pickup_pregrant.txt; then echo "FAIL: test_pickup passes on the model before the GRANT hold (the partner's GRANT at once)"; exit 1; fi
# gate032 (pair run g032r5n, 2026-11-14): the stage gate's timeout applies a waiting Barry-half jump instead of the bare area change under the human; built as 0.3.1 (the change always goes ahead) the checks have to fail
"$ZIG" cc $CF -o build/test_gate.exe test_gate.c
if ./build/test_gate.exe > build/test_gate.txt; then tail -1 build/test_gate.txt; else grep "^FAIL" build/test_gate.txt; echo "FAIL: test_gate"; exit 1; fi
"$ZIG" cc $CF -DWL_MODEL_BEFORE_G032 -o build/test_gate_pre.exe test_gate.c
if ./build/test_gate_pre.exe > build/test_gate_pre.txt; then echo "FAIL: test_gate passes on the model of 0.3.1 (the area change always goes ahead)"; exit 1; fi
# pgate034 (0.3.4): the partner gate of the stage change (native/pgate_logic.h): the hold's strip, the call, the player's hold limit; built as 0.3.3 (25 s, silent, no call) the checks have to fail
"$ZIG" cc $CF -o build/test_pgate.exe test_pgate.c
if ./build/test_pgate.exe > build/test_pgate.txt; then tail -1 build/test_pgate.txt; else grep "^FAIL" build/test_pgate.txt; echo "FAIL: test_pgate"; exit 1; fi
"$ZIG" cc $CF -DPG_MODEL_033 -o build/test_pgate_033.exe test_pgate.c
if ./build/test_pgate_033.exe > build/test_pgate_033.txt; then echo "FAIL: test_pgate passes on the model of 0.3.3 (silent 25 s hold, no call)"; exit 1; fi
# scene032 (notes: the owner saw cutscenes out of step between the PCs): the stock start points 7 / 8 hold for the partner, the skip vote of both players, one start per
# in-engine scene and PC, the door mirror moves a scene set model only forward (native/scene_logic.h); built as rel032 (no kind 7, kind 8 only while the glue ran, one PC skips alone,
# the hash dedupe, backward door steps) the checks have to fail
"$ZIG" cc $CF -o build/test_scene.exe test_scene.c
if ./build/test_scene.exe > build/test_scene.txt; then tail -1 build/test_scene.txt; else grep "^FAIL" build/test_scene.txt; echo "FAIL: test_scene"; exit 1; fi
"$ZIG" cc $CF -DSC_MODEL_REL032 -o build/test_scene_pre.exe test_scene.c
if ./build/test_scene_pre.exe > build/test_scene_pre.txt; then echo "FAIL: test_scene passes on the model of rel032 (the checks do not discriminate)"; exit 1; fi
# 0.3.2 final regression (r032fa): only the scene's own actor is created on the client (a layout one of its enemy units names, sequence state 7); built as the first actor rule
# (every creation while a scene starts or plays: a snake only the guest made at The Struggle's opening) the checks have to fail
"$ZIG" cc $CF -DSC_MODEL_ACTOR_ANY -o build/test_scene_preactor.exe test_scene.c
if ./build/test_scene_preactor.exe > build/test_scene_preactor.txt; then echo "FAIL: test_scene passes on the first actor rule (every creation during a scene)"; exit 1; fi
# the grab scene crash (playtest 2026-12-28 15:17): built as the logic that sent and submitted every request the checks have to fail
"$ZIG" cc $CF -DSC_MODEL_BEFORE_REQPTR -o build/test_scene_prereqptr.exe test_scene.c
if ./build/test_scene_prereqptr.exe > build/test_scene_prereqptr.txt; then echo "FAIL: test_scene passes on the model before the request pointer check"; exit 1; fi
# the guest stuck after the knife / lantern scene (playtest 2026-12-28 15:56): built as the logic that applied the partner's scenario markers at once the checks have to fail
"$ZIG" cc $CF -DSC_MODEL_BEFORE_SFHOLD -o build/test_scene_presfhold.exe test_scene.c
if ./build/test_scene_presfhold.exe > build/test_scene_presfhold.txt; then echo "FAIL: test_scene passes on the model before the scenario marker hold"; exit 1; fi
# playtest 2026-12-29: the partner's scene end cut a running scene, and the "first scene after the load" window stayed open after somebody had walked
for m in CUT WALK VOTE_OPEN; do
    "$ZIG" cc $CF -DSC_MODEL_BEFORE_$m -o build/test_scene_pre_$m.exe test_scene.c
    if ./build/test_scene_pre_$m.exe > build/test_scene_pre_$m.txt; then echo "FAIL: test_scene passes on the model SC_MODEL_BEFORE_$m"; exit 1; fi
done
# shelf scene: the partner's blows still go out, and the no-holder escape waits it out and a moment more; built without each rule the checks have to fail
for m in SHELF_MHIT SHELF_HOLD SHELF_GRACE SHELF_TURN BOARD_BREAK BOXBREAK SHELF_FRESH WINDOW SHELF_END SHELF_HP VIEW_BACK KICK SHELF_AFTER VIEW_FREE DRAWER PRISON FLAME_STATE SIDE GLIDE ZOMBIE_STEP VIEW_OWN SKIPLOG; do
    "$ZIG" cc $CF -DOS_MODEL_BEFORE_$m -o build/test_objsync_pre_$m.exe test_objsync.c
    if ./build/test_objsync_pre_$m.exe > build/test_objsync_pre_$m.txt; then echo "FAIL: test_objsync passes on the model OS_MODEL_BEFORE_$m"; exit 1; fi
done
# the partner's lantern light between two samples (native/aimpt_logic.h); given as it comes the checks have to fail
"$ZIG" cc $CF -o build/test_aimpt.exe test_aimpt.c
if ./build/test_aimpt.exe > build/test_aimpt.txt; then tail -1 build/test_aimpt.txt; else grep "^FAIL" build/test_aimpt.txt | head -20; echo "FAIL: test_aimpt"; exit 1; fi
"$ZIG" cc $CF -DAP_MODEL_BEFORE_SMOOTH -o build/test_aimpt_pre.exe test_aimpt.c
if ./build/test_aimpt_pre.exe > build/test_aimpt_pre.txt; then echo "FAIL: test_aimpt passes on the model before the smoothing"; exit 1; fi
# the "free my character" key (native/unstuck_logic.h); built as a rule that never refuses the checks have to fail
"$ZIG" cc $CF -o build/test_unstuck.exe test_unstuck.c
if ./build/test_unstuck.exe > build/test_unstuck.txt; then tail -1 build/test_unstuck.txt; else grep "^FAIL" build/test_unstuck.txt; echo "FAIL: test_unstuck"; exit 1; fi
"$ZIG" cc $CF -DUS_MODEL_NO_REFUSAL -o build/test_unstuck_pre.exe test_unstuck.c
if ./build/test_unstuck_pre.exe > build/test_unstuck_pre.txt; then echo "FAIL: test_unstuck passes on a rule that never refuses"; exit 1; fi
"$ZIG" cc $CF -DUS_MODEL_BEFORE_WALK_LOCK -o build/test_unstuck_prewalk.exe test_unstuck.c
if ./build/test_unstuck_prewalk.exe > build/test_unstuck_prewalk.txt; then echo "FAIL: test_unstuck passes without the walk lock rule"; exit 1; fi
"$ZIG" cc $CF -DUS_MODEL_BEFORE_SOLO -o build/test_unstuck_presolo.exe test_unstuck.c
if ./build/test_unstuck_presolo.exe > build/test_unstuck_presolo.txt; then echo "FAIL: test_unstuck passes with no offline key"; exit 1; fi
"$ZIG" cc $CF -o build/test_save_backup.exe test_save_backup.c
if ./build/test_save_backup.exe > build/test_save_backup.txt; then tail -1 build/test_save_backup.txt; else grep "^FAIL" build/test_save_backup.txt; echo "FAIL: test_save_backup"; exit 1; fi
"$ZIG" cc $CF -DSB_MODEL_BEFORE_BACKUP -o build/test_save_backup_pre.exe test_save_backup.c
if ./build/test_save_backup_pre.exe > build/test_save_backup_pre.txt; then echo "FAIL: test_save_backup passes on a grant that ignores the save"; exit 1; fi
# the F10 panel (native/panel_logic.h): built without any one of its rules the checks have to fail
"$ZIG" cc $CF -o build/test_panel.exe test_panel.c
if ./build/test_panel.exe > build/test_panel.txt; then tail -1 build/test_panel.txt; else grep "^FAIL" build/test_panel.txt; echo "FAIL: test_panel"; exit 1; fi
for m in SLOTS OWNED NATALIA P2GUNS COOP RAID DEAD REFILL ARM DRAIN; do
    "$ZIG" cc $CF -DPN_MODEL_BEFORE_$m -o build/test_panel_pre.exe test_panel.c
    if ./build/test_panel_pre.exe > build/test_panel_pre.txt; then echo "FAIL: test_panel passes on the model before $m"; exit 1; fi
done
# the F6 / F11 / F12 panels: initial target, buying skills, switching, the last events, the privacy filter, the keys
"$ZIG" cc $CF -o build/test_panels2.exe test_panels2.c
if ./build/test_panels2.exe > build/test_panels2.txt; then tail -1 build/test_panels2.txt; else grep "^FAIL" build/test_panels2.txt; echo "FAIL: test_panels2"; exit 1; fi
for m in PN_MODEL_BEFORE_TARGET PN_MODEL_BEFORE_SWITCH PN_MODEL_BEFORE_KEYS SK_MODEL_BEFORE_REQ SK_MODEL_BEFORE_PRICE SK_MODEL_BEFORE_MAX SK_MODEL_BEFORE_FREE RP_MODEL_BEFORE_RING RP_MODEL_BEFORE_PRIVACY; do
    "$ZIG" cc $CF -D$m -o build/test_panels2_pre.exe test_panels2.c
    if ./build/test_panels2_pre.exe > build/test_panels2_pre.txt; then echo "FAIL: test_panels2 passes on $m"; exit 1; fi
done
"$ZIG" cc $CF -o build/test_radio.exe test_radio.c
"$ZIG" cc $CF -o build/test_warp.exe test_warp.c
# the warp back to a part start (run w1 2026-11-07 13:10: no player, black screen): built as the first version the checks have to fail
"$ZIG" cc $CF -DWL_MODEL_BEFORE_W1 -o build/test_warp_prew1.exe test_warp.c
if ./build/test_warp_prew1.exe > build/test_warp_prew1.txt; then echo "FAIL: test_warp passes on the model before the part-start fix"; exit 1; fi
# the retry coupling (the pause menu's Retry split the pair): built as rev2-int before it the checks have to fail
"$ZIG" cc $CF -DWL_MODEL_BEFORE_RC -o build/test_warp_prerc.exe test_warp.c
if ./build/test_warp_prerc.exe > build/test_warp_prerc.txt; then echo "FAIL: test_warp passes on the model before the retry coupling"; exit 1; fi
# 0.3.1 R1: the Barry-half start jump repeated until the partner answers from part 1, the partner idempotent (notes/fix031-plan.md); built as 0.3.0 the checks have to fail
"$ZIG" cc $CF -DWL_MODEL_BEFORE_031 -o build/test_warp_pre031.exe test_warp.c
if ./build/test_warp_pre031.exe > build/test_warp_pre031.txt; then echo "FAIL: test_warp passes on the model of 0.3.0 (one jump, no answer)"; exit 1; fi
# 0.2.0 MHIT: the client's real blows on enemy replicas (native/meleehit_logic.h); built as rev2-int a8a067e (the skipped replica update looked at nothing) the checks have to fail
"$ZIG" cc $CF -o build/test_meleehit.exe test_meleehit.c
"$ZIG" cc $CF -DMH_MODEL_BEFORE_FIX -o build/test_meleehit_pre.exe test_meleehit.c
if ./build/test_meleehit_pre.exe > build/test_meleehit_pre.txt; then echo "FAIL: test_meleehit passes on the model before the MHIT fix"; exit 1; fi
# the host's dead-enemy guard of pair run m1 (2026-11-08): built as the logic before it the checks have to fail
"$ZIG" cc $CF -DMH_MODEL_BEFORE_DEADGUARD -o build/test_meleehit_predead.exe test_meleehit.c
if ./build/test_meleehit_predead.exe > build/test_meleehit_predead.txt; then echo "FAIL: test_meleehit passes on the model before the dead-enemy guard"; exit 1; fi
# combat2: the host's part damage for a client's blow (pair run combat2-a: a client's head shot gave no head stagger); built as the logic before it the checks have to fail
"$ZIG" cc $CF -DMH_MODEL_BEFORE_PARTDMG -o build/test_meleehit_prepart.exe test_meleehit.c
if ./build/test_meleehit_prepart.exe > build/test_meleehit_prepart.txt; then echo "FAIL: test_meleehit passes on the model before the part damage"; exit 1; fi
# LAB aim aid `net aim` (native/aim_logic.h): the shot vector of this PC's human turned to a target; built as the lab tool before it (body turned only) the checks have to fail
"$ZIG" cc $CF -o build/test_aim.exe test_aim.c
"$ZIG" cc $CF -DAIM_MODEL_BEFORE_FIX -o build/test_aim_pre.exe test_aim.c
if ./build/test_aim_pre.exe > build/test_aim_pre.txt; then echo "FAIL: test_aim passes on the model before the aim aid"; exit 1; fi
# 0.2.0 grapple prompt (native/grapple_logic.h): the replica's alerted bit follows the host record; built as the logic before it (the record's +0x37B8 never applied) the checks have to fail
"$ZIG" cc $CF -o build/test_grapple.exe test_grapple.c
"$ZIG" cc $CF -DGP_MODEL_BEFORE_FIX -o build/test_grapple_pre.exe test_grapple.c
if ./build/test_grapple_pre.exe > build/test_grapple_pre.txt; then echo "FAIL: test_grapple passes on the model before the alert mirror"; exit 1; fi
# the notice byte of the pair run m1 (2026-11-08 04:33, +0x6F8B kept by the replica): built as 3d85f44 (alert mirror only) the checks have to fail
"$ZIG" cc $CF -DGP_MODEL_BEFORE_NOTICE -o build/test_grapple_prenotice.exe test_grapple.c
if ./build/test_grapple_prenotice.exe > build/test_grapple_prenotice.txt; then echo "FAIL: test_grapple passes on the model before the notice mirror"; exit 1; fi
# combat2 (notes\combat2.md): the puppet shows the partner's grapple ids and the host drops the puppet's own blows; built as rev2-int 5a0af8d (mask without them, no drop) the checks have to fail
"$ZIG" cc $CF -o build/test_combat2.exe test_combat2.c
"$ZIG" cc $CF -DGP_MODEL_BEFORE_PUPPET -o build/test_combat2_pre.exe test_combat2.c
if ./build/test_combat2_pre.exe > build/test_combat2_pre.txt; then echo "FAIL: test_combat2 passes on the model before the puppet fix"; exit 1; fi
# combat3 (notes\combat3.md): the puppet replays the partner's knife, throws, dodge, crouch, flashlight, reload, heal and hit reactions, and an action the puppet drops at
# once is not switched to again every pass; built as rev2-int f0c66af (the combat2 mask, the plain rule) the checks have to fail
"$ZIG" cc $CF -o build/test_combat3.exe test_combat3.c
"$ZIG" cc $CF -DPA_MODEL_BEFORE_C3 -o build/test_combat3_pre.exe test_combat3.c
if ./build/test_combat3_pre.exe > build/test_combat3_pre.txt; then echo "FAIL: test_combat3 passes on the model before the combat3 fix"; exit 1; fi
"$ZIG" cc $CF -DPA_MODEL_BEFORE_DRIVEBIT -o build/test_combat3_predrive.exe test_combat3.c
if ./build/test_combat3_predrive.exe > build/test_combat3_predrive.txt; then echo "FAIL: test_combat3 passes on drive 1 without the apply bit"; exit 1; fi
# a co-op door: the partner's copy finishes its opening; built as the logic before it the checks have to fail
"$ZIG" cc $CF -DPA_MODEL_BEFORE_TAIL -o build/test_combat3_pretail.exe test_combat3.c
if ./build/test_combat3_pretail.exe > build/test_combat3_pretail.txt; then echo "FAIL: test_combat3 passes on the model before the script tail"; exit 1; fi
# the step down plays the engine's own fall, and a scripted pose ends with its owner's (playtest 2026-12-29); built as the logic before it the checks have to fail
"$ZIG" cc $CF -DPA_MODEL_BEFORE_FALL -o build/test_combat3_prefall.exe test_combat3.c
if ./build/test_combat3_prefall.exe > build/test_combat3_prefall.txt; then echo "FAIL: test_combat3 passes on the model before the step down"; exit 1; fi
# 0.3.2 anim032 (notes\motion-mirror.md): the puppet plays its owner's motions where the action mirror cannot (doors, levers, pickups, ladders, climbs), bank 15 references balanced,
# a skipped lever / board / rock step carries the handle's motion, the STATE tail keeps the 60 bytes of 0.3.1; built as rel032 cfd6200 (no motion mirror) the checks have to fail
"$ZIG" cc $CF -o build/test_pmot.exe test_pmot.c ../native/coop_proto.c
if ./build/test_pmot.exe > build/test_pmot.txt; then tail -1 build/test_pmot.txt; else grep "^FAIL" build/test_pmot.txt; tail -1 build/test_pmot.txt; echo "FAIL: test_pmot"; exit 1; fi
"$ZIG" cc $CF -DPM_MODEL_BEFORE -o build/test_pmot_pre.exe test_pmot.c ../native/coop_proto.c
if ./build/test_pmot_pre.exe > build/test_pmot_pre.txt; then echo "FAIL: test_pmot passes on the model before the motion mirror"; exit 1; fi
# ladders and falls: the collision sweep off while the owner is in such a move, the hold's own idle pose answered at once; built without each the checks have to fail
for m in SWEEP HOLDFREE SHELFQTE; do
    "$ZIG" cc $CF -DPM_MODEL_BEFORE_$m -o build/test_pmot_pre_$m.exe test_pmot.c ../native/coop_proto.c
    if ./build/test_pmot_pre_$m.exe > build/test_pmot_pre_$m.txt; then echo "FAIL: test_pmot passes on the model PM_MODEL_BEFORE_$m"; exit 1; fi
done
# the puppet's walk (playtest 2026-12-28): the owner's stride reaches the engine's record of a remote player; built as the logic before it the checks have to fail
"$ZIG" cc $CF -o build/test_stride.exe test_stride.c ../native/coop_proto.c
if ./build/test_stride.exe > build/test_stride.txt; then tail -1 build/test_stride.txt; else grep "^FAIL" build/test_stride.txt; echo "FAIL: test_stride"; exit 1; fi
"$ZIG" cc $CF -DSD_MODEL_BEFORE -o build/test_stride_pre.exe test_stride.c ../native/coop_proto.c
if ./build/test_stride_pre.exe > build/test_stride_pre.txt; then echo "FAIL: test_stride passes on the model before the stride fix"; exit 1; fi
"$ZIG" cc $CF -DSD_MODEL_BEFORE_DIR -o build/test_stride_predir.exe test_stride.c ../native/coop_proto.c
if ./build/test_stride_predir.exe > build/test_stride_predir.txt; then echo "FAIL: test_stride passes on the model before the direction fix"; exit 1; fi
"$ZIG" cc $CF -DSD_MODEL_BEFORE_DASH -o build/test_stride_predash.exe test_stride.c ../native/coop_proto.c
if ./build/test_stride_predash.exe > build/test_stride_predash.txt; then echo "FAIL: test_stride passes on the model before the fast run"; exit 1; fi
"$ZIG" cc $CF -DSD_MODEL_BEFORE_DASHTIME -o build/test_stride_predasht.exe test_stride.c ../native/coop_proto.c
if ./build/test_stride_predasht.exe > build/test_stride_predasht.txt; then echo "FAIL: test_stride passes on the model before the dash timer"; exit 1; fi
# playtest 2026-12-29: the legs in the aim, the reload and the quick turn; built as the logic that sent only the steps of the walk the checks have to fail
"$ZIG" cc $CF -DSD_MODEL_BEFORE_FULL -o build/test_stride_prefull.exe test_stride.c ../native/coop_proto.c
if ./build/test_stride_prefull.exe > build/test_stride_prefull.txt; then echo "FAIL: test_stride passes on the model that sends only the walk"; exit 1; fi
# combat4 (notes\combat4.md): the partner's inventory copy follows its owner (consumed items, rounds, herbs, the GUI hand-over, checkpoint / retry), the puppet's hand
# follows an empty hand and the light, the partner's throw is shown with its damage once; built as rev2-int 7f75163 (only PICKUP / GRANT, the hand set for slots 1..3, no throw) the checks have to fail
"$ZIG" cc $CF -o build/test_combat4.exe test_combat4.c
./build/test_combat4.exe || { echo "FAIL: test_combat4"; exit 1; }
"$ZIG" cc $CF -DIM_MODEL_BEFORE_C4 -DEQ_MODEL_BEFORE_C4 -DTH_MODEL_BEFORE_C4 -o build/test_combat4_pre.exe test_combat4.c
if ./build/test_combat4_pre.exe > build/test_combat4_pre.txt; then echo "FAIL: test_combat4 passes on the model before the combat4 fix"; exit 1; fi
# combat4 follow-up: the battery-only changes of Moira's light are throttled; built as rev2-int 3e55c72 (every change at once) the check has to fail
"$ZIG" cc $CF -DIM_MODEL_BEFORE_THROTTLE -o build/test_combat4_prethr.exe test_combat4.c
if ./build/test_combat4_prethr.exe > build/test_combat4_prethr.txt; then echo "FAIL: test_combat4 passes on the model before the battery throttle"; exit 1; fi
# flashlive CH1 (pair run flashlive-a 22:50): the real inventory screen's pass ran outside the vf5 bracket and the mirror took the bottle back; built as rev2-int 6b40a90
# (no per-frame pass watcher) the checks have to fail
"$ZIG" cc $CF -DIM_MODEL_BEFORE_FL -o build/test_combat4_prefl.exe test_combat4.c
if ./build/test_combat4_prefl.exe > build/test_combat4_prefl.txt; then echo "FAIL: test_combat4 passes on the model before the pass watcher"; exit 1; fi
# bomb (notes\bomb.md): the partner's thrown bomb has one damage path (the thrower's real explosion; the copy explodes for the eye through BOOM, its blows dropped by the
# copy table), the kill credit of a weapon's / a burn tick's blow, the MHIT log budgets; built as rev2-int b94ff2e (no BOOM, P2 by +0x19C0 only, one log budget) the checks have to fail
"$ZIG" cc $CF -o build/test_bomb.exe test_bomb.c
if ./build/test_bomb.exe > build/test_bomb.txt; then tail -1 build/test_bomb.txt; else grep "^FAIL\|case" build/test_bomb.txt; echo "FAIL: test_bomb"; exit 1; fi
"$ZIG" cc $CF -DBOMB_MODEL_BEFORE -DMH_MODEL_BEFORE_BOMB -o build/test_bomb_pre.exe test_bomb.c
if ./build/test_bomb_pre.exe > build/test_bomb_pre.txt; then echo "FAIL: test_bomb passes on the model before the bomb fix"; exit 1; fi
"$ZIG" cc $CF -o build/test_testbox.exe test_testbox.c
"$ZIG" cc $CF -o build/test_devreset.exe test_devreset.c
"$ZIG" cc $CF -o build/test_pad.exe test_pad.c
# flashlive R2-6 (pair runs l5f..l5i, combat4 c): every load swapped the seats of a slot-1 human (the game's spawn), its cPad read pad 0 = a neutral game user
# while the real pad goes to game user 1; the suite must pass, the model before the fix (rev2-int 6b40a90) must fail
if ./build/test_pad.exe > build/test_pad.txt; then tail -1 build/test_pad.txt; else grep "^FAIL" build/test_pad.txt; echo "FAIL: test_pad"; exit 1; fi
"$ZIG" cc $CF -DPAD_MODEL_BEFORE_R26 -o build/test_pad_prer26.exe test_pad.c
if ./build/test_pad_prer26.exe > build/test_pad_prer26.txt; then echo "FAIL: test_pad passes on the model before R2-6"; exit 1; fi
"$ZIG" cc $CF -o build/test_downed.exe test_downed.c
# 0.2.0 lobby-must: the in-game rules for a lost partner / host, End Co-Op and the end of Episode 1 (native/lobbymust_logic.h)
"$ZIG" cc $CF -I"$ENET/include" -o build/test_lobbymust.exe test_lobbymust.c
if ./build/test_lobbymust.exe > build/test_lobbymust.txt; then tail -1 build/test_lobbymust.txt; else grep "^FAIL" build/test_lobbymust.txt; echo "FAIL: test_lobbymust"; exit 1; fi
# 0.3.0 all-episodes: the end rule covers every episode of the room and waits for a played stage (the game's start passes a stage 9000); built as the 0.2.x rule (Episode 1 only, no latch) the checks have to fail
"$ZIG" cc $CF -DLM_MODEL_BEFORE_ALLEP -I"$ENET/include" -o build/test_lobbymust_pre.exe test_lobbymust.c
if ./build/test_lobbymust_pre.exe > build/test_lobbymust_pre.txt; then echo "FAIL: test_lobbymust passes on the 0.2.x end rule (Episode 1 only)"; exit 1; fi
# the CANCEL + BEGIN case of run C on rev2-int (2026-11-07 06:53) must describe what the logic before the fix did NOT do: built as that model the checks have to fail
"$ZIG" cc $CF -DDL_MODEL_BEFORE_RUNC0653 -o build/test_downed_pre0653.exe test_downed.c
if ./build/test_downed_pre0653.exe > build/test_downed_pre0653.txt; then echo "FAIL: test_downed passes on the model before the run C 06:53 fix (the checks do not discriminate)"; exit 1; fi
# the main-role down of run C (2026-11-07 08:22): built as the logic before that fix the checks have to fail
"$ZIG" cc $CF -DDL_MODEL_BEFORE_ENGINE_TIME -o build/test_downed_preengine.exe test_downed.c
if ./build/test_downed_preengine.exe > build/test_downed_preengine.txt; then echo "FAIL: test_downed passes when the engine's full hold is thrown away"; exit 1; fi
"$ZIG" cc $CF -DDL_MODEL_BEFORE_RUNC0822 -o build/test_downed_pre0822.exe test_downed.c
if ./build/test_downed_pre0822.exe > build/test_downed_pre0822.txt; then echo "FAIL: test_downed passes on the model before the run C 08:22 fix"; exit 1; fi
"$ZIG" cc $CF -o build/test_gametex.exe test_gametex.c ../native/gametex.c
ARC=""
for d in "${GAME_DIR:-}" ../../game ../../work/game; do
    [ -n "$d" ] && [ -f "$d/nativePCNext/arc/DX9NEXT/Msg_eng.arc" ] && ARC="$d/nativePCNext/arc/DX9NEXT/Msg_eng.arc" && break
done
if [ -n "$ARC" ]; then ./build/test_gametex.exe "$ARC" rev2; else echo "(no game folder found: only the inflate checks run; set GAME_DIR=<game folder>)"; ./build/test_gametex.exe; fi
# 0.2.0 lobby-must: the End Co-Op row is drawn by the game's own GUI font: every character of its label / help must be a glyph of that language's face
"$ZIG" cc $CF -o build/test_lm_glyphs.exe test_lm_glyphs.c ../native/gametex.c ../native/lobby_text.c
if [ -n "$ARC" ]; then ./build/test_lm_glyphs.exe "${ARC%/*}"; else ./build/test_lm_glyphs.exe; fi
# the lobby overlay's device Reset path without a device: release + render, 3 rounds, with the game's own faces when a game folder was found. Rev1's shared
# Japanese face once crashed its live game at the first Reset with a double free (0xC0000374); the heaps must stay valid, no GDI object may leak per round
"$ZIG" cc -target "$TARGET" -O1 -g -Wall -Wno-unused-function -o build/overlay_preview.exe overlay_preview.c ../native/overlay.c ../native/gametex.c ../native/lobby_text.c -ld3d9 -lgdi32 -luser32 -lm
if ./build/overlay_preview.exe --reset-cycle "${ARC%/*}" | grep "^reset cycle: 3 x release + render ok"; then :; else echo "FAIL: overlay reset cycle"; exit 1; fi
# 0.2.0 lobby-must: every in-game strip (loss, end of Episode 1, waiting, silence, downed) fits the one-line strip at 16:9, 16:10, 4:3 and 5:4 with a long name
if ./build/overlay_preview.exe --banner-fit | tail -1 | grep ", 0 too wide,"; then :; else echo "FAIL: a strip is too wide"; exit 1; fi
# 0.2.0 resilience texts (refusal reasons, the partner-silent strip) in 12 languages: formats, lengths, UTF-8
"$ZIG" cc $CF -o build/test_resil.exe test_resil.c ../native/lobby_text.c
if ./build/test_resil.exe > build/test_resil.txt; then tail -1 build/test_resil.txt; else grep "^FAIL" build/test_resil.txt; echo "FAIL: test_resil"; exit 1; fi
# lang (owner 2026-11-08): no co-op text of a non-English language falls back to English: every own column, the CJK columns of Latin-only stock entries, every English
# reason of coop_steam.c, and (with the game folder) the caption the game itself shows in each language
"$ZIG" cc $CF -o build/test_lang.exe test_lang.c ../native/lobby_text.c
if ./build/test_lang.exe "${ARC%/nativePCNext/*}" > build/test_lang.txt; then tail -2 build/test_lang.txt; else grep "^FAIL" build/test_lang.txt; tail -1 build/test_lang.txt; echo "FAIL: test_lang"; exit 1; fi
# 0.3.4 pause-menu co-op settings page: the rows per mode, the downed cycle, the input cycle, all 12 languages
"$ZIG" cc $CF -I"$ENET/include" -o build/test_pausepanel.exe test_pausepanel.c ../native/lobby_text.c
if ./build/test_pausepanel.exe > build/test_pausepanel.txt; then tail -1 build/test_pausepanel.txt; else grep "^FAIL" build/test_pausepanel.txt; echo "FAIL: test_pausepanel"; exit 1; fi
# playtest 2026-12-30: Natalia's point lit the weak point on the host's PC only
"$ZIG" cc $CF -o build/test_natmark.exe test_natmark.c
if ./build/test_natmark.exe > build/test_natmark.txt; then tail -1 build/test_natmark.txt; else grep "^FAIL" build/test_natmark.txt; echo "FAIL: test_natmark"; exit 1; fi
"$ZIG" cc $CF -DNM_MODEL_BEFORE -o build/test_natmark_pre.exe test_natmark.c
if ./build/test_natmark_pre.exe > build/test_natmark_pre.txt; then echo "FAIL: test_natmark passes when nothing is sent"; exit 1; fi
"$ZIG" cc $CF -o build/test_netstat.exe test_netstat.c
if ./build/test_netstat.exe > build/test_netstat.txt; then tail -1 build/test_netstat.txt; else grep "^FAIL" build/test_netstat.txt; echo "FAIL: test_netstat"; exit 1; fi
# playtest 2026-12-30: a busy hard disk held the game's thread for up to 955 ms on a log line; written by the calling thread the checks have to fail
"$ZIG" cc $CF -o build/test_logring.exe test_logring.c
if ./build/test_logring.exe > build/test_logring.txt; then tail -1 build/test_logring.txt; else grep "^FAIL" build/test_logring.txt | head -20; echo "FAIL: test_logring"; exit 1; fi
"$ZIG" cc $CF -DLS_MODEL_BEFORE_WRITER -o build/test_logring_pre.exe test_logring.c
if ./build/test_logring_pre.exe > build/test_logring_pre.txt; then echo "FAIL: test_logring passes when the game's thread writes the file"; exit 1; fi
# 0.3.6: the crash log names the game's own failed check (the assert function ends the game by writing to address 0) and logs the other fatal exception codes
"$ZIG" cc $CF -o build/test_crashlog.exe test_crashlog.c
if ./build/test_crashlog.exe > build/test_crashlog.txt; then tail -1 build/test_crashlog.txt; else grep "^FAIL" build/test_crashlog.txt; echo "FAIL: test_crashlog"; exit 1; fi
# 0.3.4 split-screen layout (native/layout_logic.h): the viewport rects of the stock and the side-by-side layout
"$ZIG" cc $CF -o build/test_layout.exe test_layout.c
if ./build/test_layout.exe > build/test_layout.txt; then tail -1 build/test_layout.txt; else grep "^FAIL" build/test_layout.txt; echo "FAIL: test_layout"; exit 1; fi
# 0.3.3 the exe gate (native/exe_variants.h + native/gate_logic.h): the table of known builds, the player's consent file, the lab switch
"$ZIG" cc $CF -o build/test_gate_exe.exe test_gate_exe.c
if ./build/test_gate_exe.exe > build/test_gate_exe.txt; then tail -1 build/test_gate_exe.txt; else grep "^FAIL" build/test_gate_exe.txt; tail -1 build/test_gate_exe.txt; echo "FAIL: test_gate_exe"; exit 1; fi
# 0.2.0 the chain rule (native/chain_logic.h): an Ultimate ASI Loader or a copy of the mod as dinput8_real.dll is never loaded, a plain wrapper is.
# Real files when present: the system's 32-bit dinput8.dll (load), the mod's own build (copy of the mod), UAL_FILES="<dll>;<dll>" (loaders, not in the repository)
# the mod installed twice: the second copy in one process stays off (needs the built DLL)
"$ZIG" cc -target x86-windows-gnu -O1 -g -Wall -DWIN32 -o build/test_twice.exe test_twice.c
for f in ../native/build/dinput8.dll "${OUT_DLL:-}"; do if [ -n "$f" ] && [ -f "$f" ]; then ./build/test_twice.exe "$f" > build/test_twice.txt || { cat build/test_twice.txt; echo "FAIL: test_twice"; exit 1; }; tail -1 build/test_twice.txt; fi; done
"$ZIG" cc $CF -o build/test_chain.exe test_chain.c
set -- ./build/test_chain.exe
for f in /c/Windows/SysWOW64/dinput8.dll; do [ -f "$f" ] && set -- "$@" --load "$f"; done
for f in ../native/build/dinput8.dll "${OUT_DLL:-}"; do [ -n "$f" ] && [ -f "$f" ] && set -- "$@" --coop "$f"; done
OLDIFS=$IFS; IFS=';'; for f in ${UAL_FILES:-}; do [ -f "$f" ] && set -- "$@" --ual "$f"; done; IFS=$OLDIFS
if "$@" > build/test_chain.txt; then tail -2 build/test_chain.txt; else cat build/test_chain.txt; echo "FAIL: test_chain"; exit 1; fi
# (ual-rev2) an Ultimate ASI Loader-like winmm.dll initialised before the mod (the mod imports winmm: the installer's copy of a player's loader runs so):
# it may write back only the mod's three log-only kernel32 hooks it wraps itself; every hook the co-op needs stays (tests/ual_test.sh, 32-bit stand-ins).
# The mod's DLL: ../native/build/dinput8.dll or OUT_DLL
UDLL=""; for f in "${OUT_DLL:-}" ../native/build/dinput8.dll; do [ -z "$UDLL" ] && [ -n "$f" ] && [ -f "$f" ] && UDLL="$f"; done
if [ -n "$UDLL" ]; then MOD_DLL="$UDLL" ZIG="$ZIG" sh ual_test.sh > build/ual_test.txt || { cat build/ual_test.txt; echo "FAIL: ual_test"; exit 1; }; tail -1 build/ual_test.txt
else echo "(ual_test: no native/build/dinput8.dll; sh native/build.sh first, or OUT_DLL=<file>)"; fi
