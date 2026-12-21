//! The BK-3 capture on the real Game (the maintainer's review of 2026-12-11):
//! an unmanned 7.5-cm Pak40 captured by a supply truck's human resupply must
//! answer clicks afterwards. The stage is a scratch mod over the shipped
//! `Data/Maps/river3d.xml` (the transfer-board tier's base): a human-resupply
//! truck (Studebaker_Cargo) and a crewless Pak40 for the player - the game's
//! own crewless rule (Artillery.cpp: MustHaveCrewToOperate && !HasServeCrew)
//! makes that gun neutral and unselectable within the first segments, the
//! exact state the tutorial's captured gun starts from. No enemies, so the
//! flow is deterministic.
//!
//! The flow is the tutorial's own: select the truck, drive it beside the gun,
//! arm the human resupply (key=C, the tutorial's binding) and right-click
//! beside the gun. ServeArtillery -> CreateCrew spawns a gun-crew formation
//! at the truck, the humans walk to the gun (ACTION_COMMAND_CATCH_ARTILLERY)
//! and capture it (CFormationCaptureArtilleryState -> SetCrew -> ChangePlayer
//! -> SetSelectable(true)).
//!
//! What is measured:
//!
//! - `world=TraceUnits()`: before the capture the gun reads player 2 (the
//!   neutral player), diplomacy EDI_NEUTRAL, can_select 0; after it, player 0,
//!   EDI_FRIEND, can_select 1 - the SELECTABLE_CHANGED the capture fired
//!   reached the client object (CMOUnit::AIUpdateActions);
//! - `world=TracePickCursor()` at the gun's screen point: the pick lists the
//!   gun, so a click there lands on it;
//! - `world=TraceSelection(0)` after the click: units=1 and the selected
//!   object is that Pak40 - the refusal CMOUnitMechanical::Select makes while
//!   bCanSelect is false did not fire.
//!
//! The clicks are screen positions at 1024x768; a click carries the screen
//! point and the world converts it through the camera, so every camera=
//! waits g1500 for the turn to settle before its click. The Game runs from a
//! scratch folder with every user path redirected, so the user's data is
//! never touched; logs stay in zig-out/local-test/bk3-capture.
//! BK_BK3_GAME names the installed Game; `zig build bk3-capture-game-reads-it`
//! sets it. Desktop and GPU, so not part of `test`.
const std = @import("std");
const timed_run = @import("timed_run.zig");
const testing = std.testing;

const scratch = "zig-out/local-test/bk3-capture";
const mod_name = "bk3_capture_test";
const map_name = "bk3_capture.xml";

/// The truck's and the gun's map positions (the map XML's coordinates, the
/// same numbers the camera anchor takes).
const truck_pos = "400x500";
const gun_pos = "600x380";
/// The human-resupply serve point: beside the gun, where the truck parks.
const serve_pos = "600x430";

/// The two objects in the map XML's own form (fmtMap.cpp SMapObjectInfo):
/// the truck for the human player, and the Pak40 also authored for the
/// player - crewless, so the game's own rule makes it neutral and
/// unselectable within the first segments (the state the tutorial's captured
/// gun starts from). FrameIndex -1: no formation, no script group.
const objects =
    obj("Studebaker_Cargo", 400, 500, 0, 1, 0, -1, 0) ++
    obj("7.5-cm Pak40", 600, 380, 0, 2, 0, -1, 0);

fn obj(comptime name: []const u8, comptime x: u32, comptime y: u32, comptime player: i32, comptime link: u32, comptime link_with: u32, comptime frame: i32, comptime dir: u32) []const u8 {
    return std.fmt.comptimePrint(
        "<item Direction=\"{d}\" Player=\"{d}\" ScriptID=\"-1\" HP=\"1\" FrameIndex=\"{d}\"><Name>{s}</Name>" ++
            "<Position x=\"{d}\" y=\"{d}\" z=\"0\"/><Link LinkID=\"{d}\" Intention=\"0\" LinkWith=\"{d}\"/></item>",
        .{ dir, player, frame, name, x, y, link, link_with },
    );
}

/// The crewless gun is captured by the game itself: the crewless artillery
/// asks for human resupply, the intendant dispatches the truck, and
/// ServeArtillery -> CreateCrew -> CATCH_ARTILLERY -> SetCrew runs without
/// any UI flow. The map XML positions load through AI2Vis (x0.7071), so the
/// gun's VIS position - the camera anchor and the trace's numbers - is
/// (424,269) and the truck's is (283,354).
const schedule =
    "g500:set=GamePlay.Remastered=ON," ++
    "g45000:world=TraceUnits()," ++
    "g10:camera=424x269,g1500:hover=513x371,g10:world=TracePickCursor()," ++
    "g10:click=513x371,g300:world=TraceSelection(0)," ++
    "g1500:shot,g10:exit";

fn envValue(allocator: std.mem.Allocator, key: []const u8) !?[]const u8 {
    var map = try testing.environ.createMap(allocator);
    const value = map.get(key) orelse return null;
    return try allocator.dupe(u8, value);
}

const Run = struct {
    log_path: []const u8,
    log: []const u8,
};

test "the captured gun answers clicks: serve, capture, then select it" {
    const io = testing.io;
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    const game = (try envValue(allocator, "BK_BK3_GAME")) orelse {
        std.debug.print("BK_BK3_GAME is not set: run zig build bk3-capture-game-reads-it\n", .{});
        return error.MissingGame;
    };
    const cwd = std.Io.Dir.cwd();
    const root = try std.fs.path.join(allocator, &.{ try std.process.currentPathAlloc(io, allocator), scratch });
    cwd.deleteTree(io, scratch) catch {};
    try writeMod(io, allocator, root);

    const run = try runGame(io, allocator, game, root, "capture");

    // The capture flipped the gun to the player and the client knows it is
    // selectable (the SELECTABLE_CHANGED reached the object).
    const captured_gun = "\"7.5-cm Pak40\" at 424,269 player 0 dip 2 can_select 1";
    try testing.expect(std.mem.indexOf(u8, run.log, captured_gun) != null);

    // The pick at the gun's screen point lists the gun: a click there lands.
    var picked = false;
    var it = std.mem.splitScalar(u8, run.log, '\n');
    while (it.next()) |line| {
        if (std.mem.indexOf(u8, line, "BK_PICK_TRACE") != null and std.mem.indexOf(u8, line, "\"7.5-cm Pak40\" at 424,269") != null)
            picked = true;
    }
    try testing.expect(picked);

    // The click selected the captured gun: units=1, and it is the Pak40.
    var selected_units = false;
    var selected_gun = false;
    var lines = std.mem.splitScalar(u8, run.log, '\n');
    while (lines.next()) |line| {
        const trimmed = std.mem.trim(u8, line, " \t\r");
        if (std.mem.startsWith(u8, trimmed, "BK_SELECTED: \"7.5-cm Pak40\" at 424,269"))
            selected_gun = true;
        if (std.mem.indexOf(u8, line, "BK_SELECTION_TRACE: units=1 ") != null)
            selected_units = true;
    }
    try testing.expect(selected_gun);
    try testing.expect(selected_units);
}

/// The mod: mod.xml and the mission map, river3d.xml with the truck and the
/// crewless gun in.
fn writeMod(io: std.Io, allocator: std.mem.Allocator, root: []const u8) !void {
    const cwd = std.Io.Dir.cwd();
    const data = try std.fs.path.join(allocator, &.{ root, "mods", mod_name, "data" });
    const maps = try std.fs.path.join(allocator, &.{ data, "maps" });
    try cwd.createDirPath(io, maps);
    try cwd.writeFile(io, .{
        .sub_path = try std.fs.path.join(allocator, &.{ data, "mod.xml" }),
        .data = "<?xml version=\"1.0\"?>\r\n<base>\r\n\t<MODName>BK3 capture test</MODName>\r\n\t<MODVersion>1.0</MODVersion>\r\n</base>\r\n",
    });
    const map = try cwd.readFileAlloc(io, "Data/Maps/river3d.xml", allocator, .limited(4 << 20));
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, map, "<Objects/>"));
    const with_objects = try std.mem.replaceOwned(u8, allocator, map, "<Objects/>", "<Objects>" ++ objects ++ "</Objects>");
    try cwd.writeFile(io, .{ .sub_path = try std.fs.path.join(allocator, &.{ maps, map_name }), .data = with_objects });
}

/// Runs the Game on the scratch mission in a scratch profile under the
/// schedule; it must exit 0. Its output is kept as `<name>.log`.
fn runGame(io: std.Io, allocator: std.mem.Allocator, game: []const u8, root: []const u8, name: []const u8) !Run {
    const cwd = std.Io.Dir.cwd();
    const user = try std.fs.path.join(allocator, &.{ root, "user", name });
    try cwd.createDirPath(io, user);
    const log_path = try std.fmt.allocPrint(allocator, "{s}/{s}.log", .{ root, name });
    var environ = try testing.environ.createMap(allocator);
    try environ.put("HOME", user);
    try environ.put("XDG_DATA_HOME", try std.fs.path.join(allocator, &.{ user, "xdg-data" }));
    try environ.put("XDG_CONFIG_HOME", try std.fs.path.join(allocator, &.{ user, "xdg-config" }));
    try environ.put("XDG_CACHE_HOME", try std.fs.path.join(allocator, &.{ user, "xdg-cache" }));
    try environ.put("XDG_STATE_HOME", try std.fs.path.join(allocator, &.{ user, "xdg-state" }));
    try environ.put("BK_USER_ROOT", user);
    try environ.put("BK_PROFILES_ROOT", try std.fs.path.join(allocator, &.{ user, "profiles" }));
    try environ.put("BK_MODS_ROOT", try std.fs.path.join(allocator, &.{ root, "mods" }));
    try environ.put("BK_MEM_REPORT", "count");
    try environ.put("BK_DEBUG_LOG", "1");
    try environ.put("BK_NO_HELP", "1");
    try environ.put("BK_MAP_TRACE", "1");
    try environ.put("BK_AUTO_UI", schedule);
    const result = try timed_run.run(allocator, io, .{
        .argv = &.{ game, "-windowed", "-mode=1024x768", "-profile=Turn", "-mod=" ++ mod_name, map_name },
        .cwd = .{ .path = user },
        .environ_map = &environ,
        .timeout = .{ .duration = .{ .raw = .fromSeconds(300), .clock = .awake } },
    });
    const log = try std.mem.concat(allocator, u8, &.{ result.stdout, result.stderr });
    try cwd.writeFile(io, .{ .sub_path = log_path, .data = log });
    if (!result.term.success()) {
        std.debug.print("the Game did not exit cleanly; log at {s}\n", .{log_path});
        return error.GameFailed;
    }
    return .{ .log_path = log_path, .log = log };
}
