/* Tests for the room list and the CO-OP panel, using the panel's real coordinates. */
#include "lobby.h"
#include "menu.h"
#include <stdio.h>
#include <string.h>

static int failures, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static Announce announce(uint32_t session, const char *name) {
    Announce a;
    memset(&a, 0, sizeof a);
    a.magic = LOBBY_MAGIC;
    a.version = SYNC_VERSION;
    a.players = 2;
    a.port = 47114;
    a.session = session;
    strncpy(a.name, name, SYNC_NAME_LEN - 1);
    return a;
}

static void test_rooms(void) {
    Lobby l;
    lobby_clear(&l);
    Announce a = announce(1, "Alice");
    CHECK(lobby_note(&l, &a, 10, 0) && lobby_count(&l) == 1, "room not added");
    CHECK(lobby_note(&l, &a, 10, 500) && lobby_count(&l) == 1, "room added twice");
    for (uint32_t i = 2; i < 10; i++) {
        Announce b = announce(i, "x");
        lobby_note(&l, &b, i, 600);
    }
    CHECK(lobby_count(&l) == LOBBY_MAX_ROOMS, "list overflow %d", lobby_count(&l));
    lobby_expire(&l, 600 + LOBBY_ROOM_TIMEOUT_MS);
    CHECK(lobby_count(&l) == 0, "stale rooms stayed %d", lobby_count(&l));
    a.magic = 7;
    CHECK(!lobby_note(&l, &a, 10, 0), "bad magic accepted");
    a = announce(1, "x");
    a.version = SYNC_VERSION + 1;
    CHECK(!lobby_note(&l, &a, 10, 0), "other mod version listed");
    a = announce(1, "abcdefghijklmnopqrstuvwxyz");
    memset(a.name, 'z', SYNC_NAME_LEN);
    lobby_note(&l, &a, 10, 0);
    CHECK(strlen(lobby_room(&l, 0)->name) < SYNC_NAME_LEN, "unterminated name");
}

static void test_names(void) {
    char a[16] = "  Al\x01ice  ", b[16] = "   ", c[16] = "\xD0\x98\xD0\xBC\xD1\x8F";
    lobby_clean_name(a, 16);
    lobby_clean_name(b, 16);
    lobby_clean_name(c, 16);
    CHECK(strcmp(a, "Alice") == 0, "got '%s'", a);
    CHECK(strcmp(b, "Player") == 0, "got '%s'", b);
    CHECK(strcmp(c, "Player") == 0, "cyrillic gave '%s'", c);
}

static void type(Menu *m, const char *s) {
    MenuAction act;
    for (; *s; s++) menu_char(m, *s, &act);
}

static void test_panel_flow(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    lobby_clear(&l);
    menu_init(&m, "Alice");
    CHECK(!menu_click(&m, &l, 100, 100, &act), "title click taken by the menu");
    CHECK(menu_click(&m, &l, 500, 650, &act) && m.open, "button did not open the panel");
    CHECK(menu_click(&m, &l, 100, 100, &act) && m.open, "click outside went through the open panel");
    CHECK(menu_click(&m, &l, 500, 195, &act) && m.focus == FOCUS_NAME, "name field not focused");
    for (int i = 0; i < 5; i++) menu_char(&m, 8, &act);
    type(&m, "Bob the very long name indeed");
    CHECK(strlen(m.name) == SYNC_NAME_LEN - 1, "name not limited: %s", m.name);
    menu_char(&m, 13, &act);
    CHECK(act == ACTION_NAME_CHANGED && m.focus == FOCUS_NONE, "enter did not commit the name");
    menu_click(&m, &l, 500, 250, &act);
    CHECK(act == ACTION_HOST, "host button action %d", act);
}

static void test_join_paths(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    Announce a = announce(1, "Alice"), b = announce(2, "Bob");
    lobby_clear(&l);
    lobby_note(&l, &a, 1, 0);
    lobby_note(&l, &b, 2, 0);
    menu_init(&m, "x");
    menu_click(&m, &l, 500, 650, &act);
    menu_click(&m, &l, 500, 390, &act);
    CHECK(act == ACTION_JOIN_ROOM && m.join_index == 1, "second room action %d index %d", act, m.join_index);
    menu_click(&m, &l, 700, 560, &act);
    CHECK(act == ACTION_NONE, "join with an empty address");
    menu_click(&m, &l, 400, 560, &act);
    type(&m, "192.168.1.5 ");
    CHECK(strcmp(m.address, "192.168.1.5") == 0, "address '%s'", m.address);
    menu_click(&m, &l, 700, 560, &act);
    CHECK(act == ACTION_JOIN_ADDRESS, "address join action %d", act);
}

static void test_room_settings(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    lobby_clear(&l);
    menu_init(&m, "x");
    m.open = true;
    m.room = ROOM_HOSTING;
    menu_click(&m, &l, 720, 230, &act);
    CHECK(m.mode == MODE_EXTENDED, "next mode %d", m.mode);
    menu_click(&m, &l, 300, 230, &act);
    menu_click(&m, &l, 300, 230, &act);
    CHECK(m.mode == MODE_VERSUS, "previous wraps to %d", m.mode);
    menu_click(&m, &l, 500, 340, &act);
    CHECK(m.last_standing, "toggle did not switch on");
    menu_click(&m, &l, 720, 410, &act);
    menu_click(&m, &l, 720, 410, &act);
    menu_click(&m, &l, 720, 410, &act);
    CHECK(m.side == SIDE_FOXY, "side %d", m.side);
    menu_click(&m, &l, 720, 410, &act);
    menu_click(&m, &l, 720, 410, &act);
    CHECK(m.side == SIDE_NIGHTMARE && strcmp(menu_side_name(MODE_VERSUS, m.side), "NIGHTMARE") == 0, "side %d", m.side);
    menu_click(&m, &l, 720, 410, &act);
    CHECK(m.side == SIDE_SURVIVOR, "side did not wrap: %d", m.side);
    for (int i = 0; i < SIDE_FOXY; i++) menu_click(&m, &l, 720, 410, &act);
    menu_click(&m, &l, 720, 230, &act);
    CHECK(m.mode == MODE_DEFAULT && m.side == 0, "side kept in a mode without sides: %d", m.side);
    m.room = ROOM_JOINED;
    menu_click(&m, &l, 720, 230, &act);
    menu_click(&m, &l, 500, 340, &act);
    CHECK(m.mode == MODE_DEFAULT && m.last_standing, "client changed room settings");
    m.mode = MODE_COOP;
    menu_click(&m, &l, 720, 410, &act);
    CHECK(m.side == SIDE_EARS, "client could not pick a side: %d", m.side);
    OverlayScene s;
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(s.text_count < OVERLAY_MAX_TEXTS && s.rect_count < OVERLAY_MAX_RECTS, "draw overflow %d %d", s.text_count, s.rect_count);
}

static void test_empty_name_keeps_the_old_one(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    lobby_clear(&l);
    menu_init(&m, "Zed");
    m.open = true;
    menu_click(&m, &l, 500, 195, &act);
    for (int i = 0; i < 3; i++) menu_char(&m, 8, &act);
    menu_click(&m, &l, 300, 500, &act);
    CHECK(strcmp(m.name, "Zed") == 0, "empty box gave '%s'", m.name);
}

static void test_github_button(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    lobby_clear(&l);
    menu_init(&m, "x");
    m.open = true;
    menu_click(&m, &l, 690, 618, &act);
    CHECK(act == ACTION_GITHUB, "lobby github action %d", act);
    m.room = ROOM_HOSTING;
    menu_click(&m, &l, 690, 618, &act);
    CHECK(act == ACTION_GITHUB, "room github action %d", act);
    menu_click(&m, &l, 400, 618, &act);
    CHECK(act == ACTION_LEAVE, "leave still works next to it: %d", act);
}

static bool shows(const OverlayScene *s, const char *text) {
    for (int i = 0; i < s->text_count; i++)
        if (strcmp(s->texts[i].text, text) == 0) return true;
    return false;
}

static void test_settings_page(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "x");
    CHECK(m.jumpscare_volume == 100, "starts at %d", m.jumpscare_volume);
    menu_click(&m, &l, 500, 650, &act);
    menu_click(&m, &l, 576, 618, &act);
    CHECK(m.settings_open && act == ACTION_NONE, "settings button did not open the page");
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(shows(&s, "JUMPSCARE VOLUME") && shows(&s, "100") && shows(&s, "BACK") && !shows(&s, "HOST A ROOM"), "page contents");
    CHECK(s.text_count < OVERLAY_MAX_TEXTS && s.rect_count < OVERLAY_MAX_RECTS, "draw overflow %d %d", s.text_count, s.rect_count);

    menu_click(&m, &l, 288, 272, &act);
    CHECK(m.jumpscare_volume == 0 && m.dragging, "left end gave %d", m.jumpscare_volume);
    menu_mouse(&m, 464, 272);
    CHECK(m.jumpscare_volume == 50, "middle gave %d", m.jumpscare_volume);
    menu_mouse(&m, 2000, 900);
    CHECK(m.jumpscare_volume == 100, "past the end gave %d", m.jumpscare_volume);
    menu_mouse(&m, -50, 272);
    CHECK(m.jumpscare_volume == 0, "before the start gave %d", m.jumpscare_volume);
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(shows(&s, "OFF"), "0 not shown as OFF");
    menu_release(&m, &act);
    CHECK(act == ACTION_SETTINGS_CHANGED && !m.dragging, "release action %d", act);
    menu_release(&m, &act);
    CHECK(act == ACTION_NONE, "a second release saved again");
    menu_mouse(&m, 464, 272);
    CHECK(m.jumpscare_volume == 0, "hovering moved the slider");

    Announce a = announce(1, "Alice");
    lobby_note(&l, &a, 1, 0);
    menu_click(&m, &l, 500, 359, &act); /* inside the first room row, below the jumpscares switch */
    CHECK(act == ACTION_NONE && !m.dragging && !m.jumpscares_off, "a room row worked under the page: %d", act);
    menu_click(&m, &l, 500, 195, &act);
    CHECK(m.focus == FOCUS_NONE, "name field focused under the page");
    menu_click(&m, &l, 576, 618, &act);
    CHECK(!m.settings_open && m.open, "back did not return");
    menu_click(&m, &l, 576, 618, &act);
    menu_escape(&m, &act);
    CHECK(!m.settings_open && m.open, "escape closed the panel, not the page");
    menu_escape(&m, &act);
    CHECK(!m.open, "second escape did not close");

    menu_click(&m, &l, 500, 650, &act);
    CHECK(m.open && !m.settings_open, "the panel reopened on the settings page");
    m.room = ROOM_HOSTING;
    menu_click(&m, &l, 576, 618, &act);
    menu_click(&m, &l, 400, 618, &act);
    CHECK(act == ACTION_NONE && m.settings_open, "leave worked under the page: %d", act);
    menu_click(&m, &l, 600, 272, &act);
    menu_escape(&m, &act);
    CHECK(act == ACTION_SETTINGS_CHANGED && !m.dragging, "escape mid-drag lost the change: %d", act);
}

static void test_room_screen(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "x");
    m.open = true;
    m.room = ROOM_HOSTING;
    menu_click(&m, &l, 500, 250, &act);
    CHECK(act == ACTION_NONE, "host button works inside a room");
    menu_click(&m, &l, 500, 620, &act);
    CHECK(act == ACTION_LEAVE, "leave action %d", act);
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(s.rect_count > 0 && s.rect_count <= OVERLAY_MAX_RECTS && s.text_count <= OVERLAY_MAX_TEXTS, "draw counts %d %d", s.rect_count, s.text_count);
    menu_escape(&m, &act);
    CHECK(!m.open, "escape did not close");
}

static void test_sweep_starts_near_and_covers_the_network(void) {
    uint32_t me = 0x0A5B04BBu, mask = 0xFFFFF000u; /* 10.91.4.187/20 */
    CHECK(lobby_sweep_address(me, mask, 0) == me, "the first probe is this machine");
    CHECK(lobby_sweep_address(me, mask, 1) == me + 1, "step 1");
    CHECK(lobby_sweep_address(me, mask, 2) == me - 1, "step 2");
    static unsigned char seen[4096];
    memset(seen, 0, sizeof seen);
    int found = 0, step;
    for (step = 0; ; step++) {
        uint32_t a = lobby_sweep_address(me, mask, step);
        if (!a) break;
        CHECK((a & mask) == (me & mask), "left the network at step %d", step);
        CHECK((a & ~mask) != 0 && (a & ~mask) != ~mask, "network or broadcast address at step %d", step);
        CHECK(!seen[a & ~mask], "repeat at step %d", step);
        seen[a & ~mask] = 1;
        if (a == 0x0A5B024Fu) found = step; /* 10.91.2.79, the friend in the report */
    }
    CHECK(step == 4094, "covered %d addresses", step);
    CHECK(found > 0 && found < 1300, "the friend took %d probes", found);

    uint32_t home = 0xC0A80105u; /* 192.168.1.5/24, near the bottom */
    memset(seen, 0, sizeof seen);
    for (step = 0; ; step++) {
        uint32_t a = lobby_sweep_address(home, 0xFFFFFF00u, step);
        if (!a) break;
        CHECK(!seen[a & 0xFF] && (a & 0xFF) != 0 && (a & 0xFF) != 255, "bad address at step %d", step);
        seen[a & 0xFF] = 1;
    }
    CHECK(step == 254, "covered %d of a /24", step);
    CHECK(lobby_sweep_address(home, 0, 1) == home + 1, "no mask should act like a /24");
    CHECK(lobby_sweep_address(home, 0, 254) == 0, "no mask should stop at a /24");
    CHECK(lobby_sweep_address(0x0A000005u, 0xFF000000u, LOBBY_SWEEP_MAX) == 0, "a huge network must be capped");
}

static void test_steam_rooms_sit_beside_wifi_rooms(void) {
    Lobby l;
    Announce a;
    lobby_clear(&l);
    memset(&a, 0, sizeof a);
    a.magic = LOBBY_MAGIC;
    a.version = SYNC_VERSION;
    a.session = 7;
    strcpy(a.name, "LAN");
    CHECK(lobby_note(&l, &a, 10, 0), "wifi room");
    CHECK(lobby_note_steam(&l, 0x0186000000000001ULL, "Friend", 0), "steam room");
    CHECK(lobby_note_steam(&l, 0x0186000000000001ULL, "Friend", 500) && lobby_count(&l) == 2, "steam room twice");
    CHECK(!lobby_note_steam(&l, 0, "Nobody", 0), "a room with no lobby");
    const Room *steam = NULL, *lan = NULL;
    for (int i = 0; i < lobby_count(&l); i++) {
        if (lobby_room(&l, i)->steam_lobby) steam = lobby_room(&l, i);
        else lan = lobby_room(&l, i);
    }
    CHECK(steam && strcmp(steam->name, "Friend") == 0 && steam->address == 0, "steam room fields");
    CHECK(lan && lan->steam_lobby == 0 && lan->address == 10, "wifi room fields");
    lobby_expire(&l, 4000);
    CHECK(lobby_count(&l) == 0, "rooms never expired");
}

static void test_the_panel_shows_the_version(void) {
    Menu m;
    Lobby l;
    OverlayScene s;
    bool shown = false;
    menu_init(&m, "A");
    lobby_clear(&l);
    m.open = true;
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    for (int i = 0; i < s.text_count; i++) shown = shown || strcmp(s.texts[i].text, "V" MOD_VERSION) == 0;
    CHECK(shown, "no version on the panel");
}

static bool has_text(const OverlayScene *s, const char *want) {
    for (int i = 0; i < s->text_count; i++)
        if (strstr(s->texts[i].text, want)) return true;
    return false;
}

/* The Steam overlay doesn't open in FNAF 4, so the host invites from the panel. */
static void test_invite_page(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "Host");
    m.open = true;
    m.room = ROOM_HOSTING;
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(!has_text(&s, "INVITE STEAM FRIENDS"), "invite button without a Steam room");
    menu_click(&m, &l, 500, 530, &act);
    CHECK(act == ACTION_NONE && !m.invite_open, "invite page opened without a Steam room");

    m.steam = m.steam_open = true;
    strcpy(m.lobby_id, "109775241234567890");
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(has_text(&s, "INVITE STEAM FRIENDS"), "no invite button on a Steam room");
    menu_click(&m, &l, 500, 530, &act);
    CHECK(act == ACTION_INVITE_OPENED && m.invite_open, "invite button gave %d", act);

    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(has_text(&s, "No Steam friends online"), "empty list not explained");
    CHECK(has_text(&s, "109775241234567890"), "lobby id not shown");
    CHECK(has_text(&s, "BACK"), "no way back");

    m.friend_count = 2;
    strcpy(m.friends[0], "Alice");
    strcpy(m.friends[1], "Bob");
    menu_click(&m, &l, 500, 206 + 50 + 20, &act);
    CHECK(act == ACTION_INVITE && m.invite_index == 1, "second friend gave %d/%d", act, m.invite_index);
    m.invited[1] = true;
    menu_click(&m, &l, 500, 206 + 50 + 20, &act);
    CHECK(act == ACTION_NONE, "a friend was invited twice");
    menu_click(&m, &l, 500, 206 + 3 * 50 + 20, &act);
    CHECK(act == ACTION_NONE && m.invite_open, "an empty row did something");
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(has_text(&s, "Alice - INVITE") && has_text(&s, "Bob - INVITED"), "rows not labelled");
    CHECK(s.rect_count <= OVERLAY_MAX_RECTS && s.text_count <= OVERLAY_MAX_TEXTS, "draw counts %d %d", s.rect_count, s.text_count);

    menu_click(&m, &l, 560, 618, &act); /* BACK, where SETTINGS sits */
    CHECK(!m.invite_open && !m.settings_open, "back went to %d %d", m.invite_open, m.settings_open);
    menu_click(&m, &l, 500, 530, &act);
    menu_escape(&m, &act);
    CHECK(!m.invite_open && m.open, "escape should leave the invite page first");

    menu_click(&m, &l, 500, 530, &act);
    m.room = ROOM_JOINED;
    menu_click(&m, &l, 500, 300, &act);
    CHECK(!m.invite_open, "a client kept the host's invite page");
}

static void test_jumpscares_switch(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "x");
    CHECK(!m.jumpscares_off, "jumpscares start off");
    m.open = true;
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(!has_text(&s, "JUMPSCARES:"), "switch shown outside the settings page");
    menu_click(&m, &l, 500, 336, &act);
    CHECK(!m.jumpscares_off, "the switch worked outside the settings page");

    menu_click(&m, &l, 576, 618, &act);
    CHECK(m.settings_open, "settings page");
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(has_text(&s, "JUMPSCARES: ON"), "switch not shown on");
    int texts = s.text_count;
    menu_click(&m, &l, 500, 336, &act);
    CHECK(m.jumpscares_off && act == ACTION_SETTINGS_CHANGED, "switch gave %d/%d", m.jumpscares_off, act);
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(has_text(&s, "JUMPSCARES: OFF") && s.text_count == texts, "switch not shown off, or text added: %d vs %d", s.text_count, texts);
    CHECK(m.jumpscare_volume == 100 && !m.dragging, "the switch moved the slider");
    menu_click(&m, &l, 500, 336, &act);
    CHECK(!m.jumpscares_off && act == ACTION_SETTINGS_CHANGED, "switch did not turn back on");
    menu_click(&m, &l, 500, 400, &act);
    CHECK(act == ACTION_NONE && !m.jumpscares_off, "a click below the switch changed it");
}

static void test_steam_note_shows(void) {
    Menu m;
    Lobby l;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "A");
    m.open = true;
    strcpy(m.steam_note, "STEAM OFF: NO STEAM_API.DLL");
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(has_text(&s, "NO STEAM_API.DLL"), "the reason Steam is off isn't shown");
}

static const OverlayText *text_at(const OverlayScene *s, int y) {
    for (int i = 0; i < s->text_count; i++)
        if (s->texts[i].y == y) return &s->texts[i];
    return NULL;
}

/* A lobby id is 18 digits, so it goes by clipboard: PASTE or Ctrl+V fills the box and Enter joins. */
static void test_paste_and_enter(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "Zed");
    menu_click(&m, &l, 500, 650, &act);
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(shows(&s, "PASTE") && shows(&s, "JOIN"), "no paste button beside the address box");
    CHECK(s.text_count < OVERLAY_MAX_TEXTS && s.rect_count < OVERLAY_MAX_RECTS, "draw overflow %d %d", s.text_count, s.rect_count);

    menu_click(&m, &l, 400, 560, &act);
    type(&m, "1.2.3.4");
    menu_click(&m, &l, 588, 568, &act);
    CHECK(act == ACTION_PASTE && m.focus == FOCUS_ADDRESS, "paste button gave %d, focus %d", act, m.focus);
    CHECK(strcmp(m.address, "1.2.3.4") == 0, "the box was emptied before anything was pasted: '%s'", m.address);
    menu_paste(&m, " 1097752\b41234567890\r\n"); /* a pasted backspace must not act as the key */
    CHECK(strcmp(m.address, "109775241234567890") == 0, "pasted '%s'", m.address);
    menu_char(&m, 13, &act);
    CHECK(act == ACTION_JOIN_ADDRESS && m.focus == FOCUS_NONE, "enter in the address box gave %d", act);

    menu_click(&m, &l, 400, 560, &act);
    for (int i = 0; i < 30; i++) menu_char(&m, 8, &act);
    menu_char(&m, 13, &act);
    CHECK(act == ACTION_NONE && m.focus == FOCUS_NONE, "enter joined an empty address: %d", act);

    menu_click(&m, &l, 400, 560, &act);
    menu_char(&m, 22, &act);
    CHECK(act == ACTION_PASTE && m.focus == FOCUS_ADDRESS, "ctrl+v in the address box gave %d", act);
    menu_paste(&m, "10.0.0.7 and far too much text after it to fit the address box at all, really");
    CHECK(strlen(m.address) == LOBBY_ADDRESS_LEN - 1 && !strchr(m.address, ' '), "a long paste gave '%s'", m.address);

    /* The button with an empty clipboard pastes nothing, and a Ctrl+V after it still adds. */
    for (int i = 0; i < LOBBY_ADDRESS_LEN; i++) menu_char(&m, 8, &act);
    type(&m, "10.0.");
    menu_click(&m, &l, 588, 568, &act);
    menu_char(&m, 22, &act);
    menu_paste(&m, "0.7");
    CHECK(strcmp(m.address, "10.0.0.7") == 0, "ctrl+v after an empty paste replaced the box: '%s'", m.address);

    menu_click(&m, &l, 500, 195, &act);
    for (int i = 0; i < 5; i++) menu_char(&m, 8, &act);
    menu_char(&m, 22, &act);
    CHECK(act == ACTION_PASTE && m.focus == FOCUS_NAME, "ctrl+v in the name box gave %d", act);
    menu_paste(&m, "Bob\tthe\nBuilder \xD0\x98 of long names");
    CHECK(strcmp(m.name, "BobtheBuilder  ") == 0, "pasted name '%s'", m.name); /* cut at the name's length */
    menu_char(&m, 13, &act);
    CHECK(act == ACTION_NAME_CHANGED && strcmp(m.name, "BobtheBuilder") == 0, "enter in the name box gave %d and '%s'", act, m.name);

    char before[LOBBY_ADDRESS_LEN];
    strcpy(before, m.address);
    menu_char(&m, 22, &act);
    CHECK(act == ACTION_NONE, "ctrl+v with no box gave %d", act);
    menu_paste(&m, "stray");
    CHECK(strcmp(m.address, before) == 0 && strcmp(m.name, "BobtheBuilder") == 0, "a paste with no box changed one");

    /* In a room there is no address box, so its keys do nothing. */
    m.focus = FOCUS_ADDRESS;
    m.room = ROOM_JOINED;
    menu_char(&m, 13, &act);
    CHECK(act == ACTION_NONE, "enter joined by address from inside a room: %d", act);
}

static void test_lobby_id_copy(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "Host");
    m.open = true;
    m.room = ROOM_HOSTING;
    m.steam = m.steam_open = true;
    menu_click(&m, &l, 500, 530, &act);
    menu_click(&m, &l, 500, 186, &act);
    CHECK(act == ACTION_NONE && !m.lobby_copied, "copied a lobby id that isn't there yet: %d", act);
    strcpy(m.lobby_id, "109775241234567890");
    m.friend_count = 1;
    strcpy(m.friends[0], "Alice");
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(shows(&s, "LOBBY ID 109775241234567890 - COPY"), "the lobby id doesn't offer a copy");
    menu_click(&m, &l, 500, 186, &act);
    CHECK(act == ACTION_COPY_LOBBY && m.lobby_copied && m.invite_open, "lobby id row gave %d", act);
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 0, &s);
    CHECK(shows(&s, "LOBBY ID 109775241234567890 - COPIED"), "the copy isn't confirmed");
    CHECK(s.rect_count <= OVERLAY_MAX_RECTS && s.text_count <= OVERLAY_MAX_TEXTS, "draw counts %d %d", s.rect_count, s.text_count);
    menu_click(&m, &l, 500, 226, &act);
    CHECK(act == ACTION_INVITE && m.invite_index == 0, "the first friend under the lobby id gave %d", act);
    menu_escape(&m, &act);
    menu_click(&m, &l, 500, 530, &act);
    CHECK(m.invite_open && !m.lobby_copied, "the page came back still saying copied");
}

/* A room that can't be joined says why, instead of being hidden or timing out on a click. */
static void test_rooms_that_cannot_be_joined(void) {
    Menu m;
    Lobby l;
    MenuAction act;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "x");
    m.open = true;
    Announce other = announce(9, "Dan");
    other.version = SYNC_VERSION + 1;
    CHECK(!lobby_note(&l, &other, 12, 1000) && lobby_count(&l) == 0, "a room on another version counts as a room");
    CHECK(lobby_other_version(&l) && strcmp(lobby_other_version(&l), "Dan") == 0, "the other version's room isn't remembered");
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 1000, &s);
    CHECK(shows(&s, "Dan - OTHER VERSION") && has_text(&s, "same release") && !shows(&s, "Looking for rooms..."), "another version isn't explained");
    menu_click(&m, &l, 500, 340, &act);
    CHECK(act == ACTION_NONE && strstr(m.status, "same release"), "its row gave %d and said '%s'", act, m.status);

    Announce full = announce(1, "Cat"), open = announce(2, "Alice");
    full.players = SYNC_MAX_PLAYERS;
    lobby_note(&l, &full, 10, 1000);
    lobby_note(&l, &open, 11, 1000);
    m.status[0] = 0;
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 1000, &s);
    CHECK(shows(&s, "Cat - 8/8 - FULL") && shows(&s, "Alice - 2/8 - JOIN") && shows(&s, "Dan - OTHER VERSION"), "rows not labelled");
    CHECK(!has_text(&s, "same release"), "the explanation covers a room row");
    menu_click(&m, &l, 500, 340, &act);
    CHECK(act == ACTION_NONE && strcmp(m.status, "That room is full") == 0, "a full room gave %d and said '%s'", act, m.status);
    menu_click(&m, &l, 500, 390, &act);
    CHECK(act == ACTION_JOIN_ROOM && m.join_index == 1, "the open room beside it gave %d/%d", act, m.join_index);
    menu_click(&m, &l, 500, 440, &act);
    CHECK(act == ACTION_NONE && strstr(m.status, "same release"), "the other version's row moved: %d '%s'", act, m.status);

    /* Steam rooms don't report a count, so they are never full. */
    lobby_note_steam(&l, 0x0186000000000001ULL, "Friend", 1000);
    Announce more = announce(3, "Eve");
    lobby_note(&l, &more, 13, 1000);
    CHECK(lobby_count(&l) == LOBBY_MAX_ROOMS, "list holds %d", lobby_count(&l));
    memset(&s, 0, sizeof s);
    menu_draw(&m, &l, 1000, &s);
    CHECK(shows(&s, "Friend - STEAM - JOIN") && !has_text(&s, "OTHER VERSION"), "a full list has no row for the other version");
    CHECK(s.rect_count <= OVERLAY_MAX_RECTS && s.text_count <= OVERLAY_MAX_TEXTS, "draw counts %d %d", s.rect_count, s.text_count);

    lobby_expire(&l, 1000 + LOBBY_ROOM_TIMEOUT_MS);
    CHECK(!lobby_other_version(&l), "the other version's room never expired");
    other.magic = 7;
    lobby_note(&l, &other, 12, 9000);
    CHECK(!lobby_other_version(&l), "a stray packet read as a room on another version");
}

static void join(Menu *m, const char *name, int side) {
    strcpy(m->other_names[m->other_count], name);
    m->other_sides[m->other_count++] = side;
    m->player_count = 1 + m->other_count;
}

/* The room shows what everyone picked, and says when the lineup can't work. */
static void test_room_lineup(void) {
    Menu m;
    Lobby l;
    OverlayScene s;
    lobby_clear(&l);
    menu_init(&m, "Zed");
    m.open = true;
    m.room = ROOM_HOSTING;
    m.player_count = 1;
#define DRAW() do { memset(&s, 0, sizeof s); menu_draw(&m, &l, 0, &s); } while (0)
    DRAW();
    CHECK(shows(&s, "1: Zed") && shows(&s, "Close this and pick New Game or Continue.") && shows(&s, "Everyone follows the host in."), "a room with no sides lost its hints");

    m.mode = MODE_VERSUS;
    m.side = SIDE_NIGHTMARE;
    DRAW();
    CHECK(shows(&s, "Nobody has picked SURVIVOR.") && text_at(&s, 462)->color == 0xFFB060, "a night with no survivor isn't warned about");
    CHECK(shows(&s, "Close this and pick New Game or Continue.") && !shows(&s, "Everyone follows the host in."), "the lineup didn't take the second hint's place");
    join(&m, "Alice", SIDE_BONNIE);
    DRAW();
    CHECK(shows(&s, "Nobody has picked SURVIVOR."), "two animatronics and no survivor isn't warned about");
    join(&m, "Bob", SIDE_SURVIVOR);
    DRAW();
    CHECK(shows(&s, "3: Zed, Alice, Bob") && shows(&s, "Alice: BONNIE, Bob: SURVIVOR") && text_at(&s, 462)->color != 0xFFB060, "lineup reads '%s'", text_at(&s, 462)->text);

    join(&m, "Christopher", SIDE_SURVIVOR);
    join(&m, "Bartholomew", SIDE_FOXY);
    DRAW();
    CHECK(shows(&s, "SURVIVOR x2, BONNIE, FOXY, NIGHTMARE"), "a long lineup reads '%s'", text_at(&s, 462)->text);
    join(&m, "Evangeline", SIDE_CHICA);
    join(&m, "Frederick", SIDE_FREDBEAR);
    join(&m, "Gwendolyn", SIDE_BONNIE);
    DRAW();
    CHECK(shows(&s, "SURVIVOR x2, ANIMATRONICS x6"), "a full room on every side reads '%s'", text_at(&s, 462)->text);
    CHECK(shows(&s, "8: Zed, Alice, Bob, Christopher, +4 MORE"), "a full room's names read '%s'", text_at(&s, 180)->text);
    for (int i = 0; i < s.text_count; i++)
        if (s.texts[i].y == 180 || s.texts[i].y == 462) CHECK(strlen(s.texts[i].text) <= MENU_LINE_MAX, "'%s' is wider than the panel", s.texts[i].text);
    CHECK(s.rect_count <= OVERLAY_MAX_RECTS && s.text_count <= OVERLAY_MAX_TEXTS, "draw counts %d %d", s.rect_count, s.text_count);

    /* Names at their longest still fit, whatever the count. */
    for (int n = 0; n <= SYNC_MAX_PEERS; n++) {
        strcpy(m.name, "ABCDEFGHIJKLMNO");
        m.other_count = 0;
        for (int i = 0; i < n; i++) join(&m, "PQRSTUVWXYZABCD", i % SIDE_COUNT);
        m.player_count = 1 + n;
        DRAW();
        CHECK(text_at(&s, 180) && strlen(text_at(&s, 180)->text) <= MENU_LINE_MAX, "%d long names read '%s'", n, text_at(&s, 180) ? text_at(&s, 180)->text : "");
        CHECK(!text_at(&s, 462) || strlen(text_at(&s, 462)->text) <= MENU_LINE_MAX, "%d long names line up as '%s'", n, text_at(&s, 462)->text);
    }
    strcpy(m.name, "Zed");

    m.room = ROOM_JOINED;
    strcpy(m.room_name, "Alice");
    m.mode = MODE_COOP;
    m.side = SIDE_EYES;
    m.other_count = 0;
    join(&m, "Alice", SIDE_EYES);
    DRAW();
    CHECK(shows(&s, "Nobody is EARS, so nobody hears breathing.") && shows(&s, "Waiting for the host to start."), "two EYES isn't warned about");
    m.side = SIDE_EARS;
    m.other_sides[0] = SIDE_EARS;
    DRAW();
    CHECK(shows(&s, "Nobody is EYES, so nobody has a light."), "two EARS isn't warned about");
    m.other_sides[0] = SIDE_NIGHTMARE; /* still on its Versus side for a moment after the host changed mode */
    DRAW();
    CHECK(shows(&s, "Nobody is EYES, so nobody has a light."), "a side from another mode counted as one of this mode's");
    m.other_sides[0] = SIDE_EYES;
    DRAW();
    CHECK(shows(&s, "Alice: EYES"), "a working pair reads '%s'", text_at(&s, 462)->text);
#undef DRAW
}

int main(void) {
    test_jumpscares_switch();
    test_paste_and_enter();
    test_lobby_id_copy();
    test_rooms_that_cannot_be_joined();
    test_room_lineup();
    test_invite_page();
    test_steam_note_shows();
    test_sweep_starts_near_and_covers_the_network();
    test_the_panel_shows_the_version();
    test_steam_rooms_sit_beside_wifi_rooms();
    test_rooms();
    test_names();
    test_panel_flow();
    test_join_paths();
    test_room_settings();
    test_github_button();
    test_settings_page();
    test_empty_name_keeps_the_old_one();
    test_room_screen();
    printf("%d menu checks, %d failures\n", checks, failures);
    return failures != 0;
}
