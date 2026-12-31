/* What an update is decided by: versions, checksums, and what GitHub says of a release, also
 * when it is cut off or damaged. And the box in the main menu, played with buttons.
 *
 * usage: update_check ROM [EMPTY_FOLDER]
 * With a folder, writes pictures of the box there. */
#include "game/render.h"
#include "platform/colors.h"
#include "platform/release.h"
#include "platform/romfile.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static const char *folder;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static void check_versions(void) {
    static const char *const rising[] = { "0.1", "v0.1.1", "0.2", "v0.9", "0.10", "0.10.1", "v0.99", "0.100", "1.0", "1.0.1" };
    int order;
    for (size_t i = 0; i < SDL_arraysize(rising); i++)
        for (size_t k = 0; k < SDL_arraysize(rising); k++)
            check(version_compare(rising[i], rising[k], &order) && (order > 0) == (i > k) && (order < 0) == (i < k), rising[i]);
    check(version_compare("0.2", "0.2.0", &order) && order == 0, "a part that isn't there is zero");
    static const char *const odd[] = { "", "v", "0.", ".2", "0.2.", "0.2-beta", "0.2 ", "latest", "0.2.3.4", "-1.2", "0.99999999999999999999", "vv0.2", "00000000000000000000000.2" };
    for (size_t i = 0; i < SDL_arraysize(odd); i++) check(!version_compare(odd[i], "0.1", &order) && !version_compare("0.1", odd[i], &order), odd[i]);
}

static void check_sum(const char *text, int times, const char *want) {
    Sha256 s;
    uint8_t sum[SHA256_SIZE];
    char hex[SHA256_SIZE * 2 + 1];
    sha256_begin(&s);
    for (int i = 0; i < times; i++) sha256_add(&s, text, strlen(text));
    sha256_end(&s, sum);
    for (int i = 0; i < SHA256_SIZE; i++) snprintf(hex + i * 2, 3, "%02x", sum[i]);
    check(strcmp(hex, want) == 0, "a checksum");
}

/* The examples of FIPS 180-4. */
static void check_sums(void) {
    check_sum("", 1, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    check_sum("abc", 1, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    check_sum("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    check_sum("a", 1000000, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

#define SUM "8ff689448ef41a03171c6ee295e08b877124c398ac55042667fed4d33ef4b377"
#define PLACE "https://github.com/o/r/releases/download/"
#define ASSET(name, state, size, digest, place) \
    "{\"url\":\"x\",\"id\":9,\"name\":\"" name "\",\"uploader\":{\"name\":\"no\",\"size\":1,\"list\":[1,[],{}]},\"state\":\"" state "\",\"size\":" size ",\"digest\":" digest ",\"browser_download_url\":\"" place "\"}"
#define ANSWER(tag, assets) "{\"body\":\"it says \\\"tag_name\\\":\\\"v9.9\\\", \\\\\",\"author\":{\"tag_name\":\"v8.8\"},\"tag_name\":\"" tag "\",\"draft\":false, \"assets\": [" assets "] ,\"x\":null,\"y\":-1.5e+3}"
#define GOOD ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:" SUM "\"", PLACE "v0.7/Game-Windows-x64.zip")

static bool reads(const char *json, Release *r) { return release_read(json, "-Windows-x64.zip", PLACE, r); }

static void check_answers(void) {
    Release r = { 0 };
    static const char whole[] = ANSWER("v0.7", ASSET("Game.apk", "uploaded", "5", "null", PLACE "b") "," GOOD);
    check(reads(whole, &r) && strcmp(r.version, "0.7") == 0 && r.size == 1234 && strcmp(r.url, PLACE "v0.7/Game-Windows-x64.zip") == 0 && r.sha256[0] == 0x8f && r.sha256[31] == 0x77, "a good answer");
    static const char *const bad[] = {
        "", "null", "[]", "{}", "{\"message\":\"API rate limit exceeded\"}", "<html>Sign in to this network</html>",
        ANSWER("v0.7", ""), ANSWER("latest", GOOD), ANSWER("v0.7", ASSET("Game-Linux.AppImage", "uploaded", "5", "\"sha256:" SUM "\"", PLACE "b")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "starter", "1234", "\"sha256:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "0", "\"sha256:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "99999999999", "\"sha256:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "null", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:abcd\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"md5:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:" SUM "\"", "https://github.com/other/r/releases/download/a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:" SUM "\"", "http://github.com/o/r/releases/download/a")),
    };
    for (size_t i = 0; i < SDL_arraysize(bad); i++) check(!reads(bad[i], &r), bad[i]);
    static char cut[sizeof whole];
    for (size_t n = 0; n < sizeof whole - 1; n++) {
        memcpy(cut, whole, n);
        cut[n] = 0;
        check(!reads(cut, &r), "an answer that was cut off");
    }
    Uint64 seed = 1;
    for (int i = 0; i < 200000; i++) { /* it must only come to an end */
        memcpy(cut, whole, sizeof whole);
        for (int k = 0; k <= i % 4; k++) cut[SDL_rand_r(&seed, sizeof whole - 1)] = "\"\\{}[],:0a"[SDL_rand_r(&seed, 10)];
        reads(cut, &r);
    }
    static char deep[100001];
    memset(deep, '[', sizeof deep - 1);
    memcpy(deep, "{\"a\":", 5);
    check(!reads(deep, &r), "a very deep one");
}

/* ---- the box ---- */

static Rom rom;
static Game g;

static void draw(const char *name) {
    static Picture p;
    static uint32_t pixels[VIEW_H][VIEW_W];
    char path[600];
    render_game(&g, &rom, &p);
    if (!folder) return;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const Dot d = p.dot[y][x];
            pixels[y][x] = d & SNES_COLOR ? (d >> 10 & 31u) * 255 / 31 << 16 | (d >> 5 & 31u) * 255 / 31 << 8 | (d & 31u) * 255 / 31 : nes_color[d & 63];
        }
    snprintf(path, sizeof path, "%s/%s.png", folder, name);
    SDL_Surface *s = SDL_CreateSurfaceFrom(VIEW_W, VIEW_H, SDL_PIXELFORMAT_XRGB8888, pixels, VIEW_W * 4);
    check(s && SDL_SavePNG(s, path), path);
    SDL_DestroySurface(s);
}

/* What the game asks for then. */
static Wish press(uint8_t buttons) {
    game_step(&g, &rom, buttons);
    const Wish wish = (Wish)g.wish;
    g.checks = false;
    game_step(&g, &rom, 0);
    return wish;
}

static void rest(int steps) {
    for (int i = 0; i < steps; i++) press(0);
}

static void show(NewsPage page) {
    news_open(&g, page);
    rest(20);
}

static void check_box(void) {
    change_set(&g, CHANGE_MENUS, true);
    change_set(&g, CHANGE_TITLE, true);
    game_title(&g);
    g.front.at_once = true;
    rest(10);
    check(front_chooses(&g), "the main menu comes");
    g.checks = true;
    check(press(0) == WISH_NOTHING && !g.news.page, "a game without a version doesn't look");
    strcpy(g.news.now, "0.99"), strcpy(g.news.fresh, "0.100");
    draw("menu");
    g.checks = true;
    check(press(0) == WISH_CHECK && g.news.page == NEWS_CHECKS, "it looks when he asks");
    const uint8_t chosen = g.front.chosen;
    check(press(BUTTON_JUMP) == WISH_NOTHING && g.news.page, "a button meant for the menu does not answer");
    rest(20);
    draw("checks");
    check(press(BUTTON_DOWN) == WISH_NOTHING && g.front.chosen == chosen, "the menu waits");
    check(press(BUTTON_START) == WISH_NO_NEWS && !g.news.page, "he can stop it");
    show(NEWS_ASKS);
    draw("asks");
    check(press(BUTTON_WHIP) == WISH_UPDATE && g.news.page == NEWS_LOADS, "the first answer is yes");
    rest(20);
    for (int i = 0; i <= 100; i++) g.news.percent = (uint8_t)i, draw(i == 40 ? "loads" : i == 100 ? "tries" : "loads-other");
    check(press(BUTTON_DOWN) == WISH_NOTHING && press(BUTTON_JUMP) == WISH_NO_NEWS && !g.news.page, "he can stop the download");
    show(NEWS_ASKS);
    press(BUTTON_RIGHT);
    check(g.news.no, "right goes to the other answer");
    draw("asks-no");
    check(press(BUTTON_START) == WISH_NO_NEWS && !g.news.page, "and that is no");
    show(NEWS_ASKS);
    check(press(BUTTON_JUMP) == WISH_NO_NEWS && !g.news.page, "so is the other button");
    static const struct { NewsPage page; const char *name; } REST[] = { { NEWS_CONFIRMS, "confirms" }, { NEWS_NEWEST, "newest" }, { NEWS_OFFLINE, "offline" }, { NEWS_ELSEWHERE, "elsewhere" }, { NEWS_FAILED, "failed" } };
    g.news.problem = "Can't write the files. Is the drive full?";
    for (size_t i = 0; i < SDL_arraysize(REST); i++) {
        show(REST[i].page);
        draw(REST[i].name);
        check(press(BUTTON_WHIP) == WISH_NO_NEWS && !g.news.page, REST[i].name);
    }
    /* Back to the original's menu, and here again. */
    show(NEWS_ASKS);
    change_set(&g, CHANGE_MENUS, false);
    rest(6);
    check(front_chooses(&g) && !g.news.page && !g.front.offers && g.front.chosen == 0, "the original has no such box");
    draw("original");
    change_set(&g, CHANGE_MENUS, true);
    rest(6);
    check(g.front.offers && g.front.chosen == LINE_NEW, "the new menu comes back");
}

int main(int argc, char **argv) {
    const char *error;
    if (argc < 2 || !romfile_find(&rom, argv[1], &error)) return printf("usage: update_check ROM [EMPTY_FOLDER]\n"), 1;
    folder = argc > 2 ? argv[2] : NULL;
    check_versions();
    check_sums();
    check_answers();
    check_box();
    printf("%d problems\n", problems);
    return problems > 0;
}
