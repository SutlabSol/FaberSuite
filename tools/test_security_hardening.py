"""Security hardening unit tests for faber_lite_loader.c, community_net.c,
firefight_stats.c, fs_social_v4.c, fs_pack_workshop.c, and fs_faberlive.c."""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT))

import mcc_test_support  # noqa: E402
from harness import function  # noqa: E402


COMMON_HARNESS_C = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char boolean;
enum { FALSE = 0, TRUE = 1 };

#include "security_common.inc"

#define ASSERT_EQ(a, b) do { \
    int _a = (int)(a), _b = (int)(b); \
    if (_a != _b) { fprintf(stderr, "line %d: %d != %d\n", __LINE__, _a, _b); return 1; } \
} while (0)

int main(void)
{
    /* 1. fl_pid_is_digits (1..16 ASCII digits only) */
    ASSERT_EQ(fl_pid_is_digits("1"), 1);
    ASSERT_EQ(fl_pid_is_digits("123456"), 1);
    ASSERT_EQ(fl_pid_is_digits("1234567890123456"), 1);
    ASSERT_EQ(fl_pid_is_digits(NULL), 0);
    ASSERT_EQ(fl_pid_is_digits(""), 0);
    ASSERT_EQ(fl_pid_is_digits("12345678901234567"), 0);
    ASSERT_EQ(fl_pid_is_digits("1234abc"), 0);
    ASSERT_EQ(fl_pid_is_digits("../1234"), 0);
    ASSERT_EQ(fl_pid_is_digits(" 1234"), 0);
    ASSERT_EQ(fl_pid_is_digits("1234 "), 0);
    ASSERT_EQ(fl_pid_is_digits("-1234"), 0);

    /* 2. community_net_url_allowed */
    ASSERT_EQ(community_net_url_allowed("https://halostats.cc/api/social?action=poll"), 1);
    ASSERT_EQ(community_net_url_allowed("HTTPS://HALOSTATS.CC/api/stats"), 1);
    ASSERT_EQ(community_net_url_allowed("http://127.0.0.1:8787/api/social"), 1);
    ASSERT_EQ(community_net_url_allowed("http://127.0.0.1/api/social"), 1);
    ASSERT_EQ(community_net_url_allowed("http://localhost:8080/api"), 1);
    ASSERT_EQ(community_net_url_allowed("http://localhost"), 1);
    ASSERT_EQ(community_net_url_allowed("http://halostats.cc/api/social"), 0);
    ASSERT_EQ(community_net_url_allowed("http://127.0.0.1.evil.com/api"), 0);
    ASSERT_EQ(community_net_url_allowed("http://localhost.evil.com/api"), 0);
    ASSERT_EQ(community_net_url_allowed("file:///c:/windows/win.ini"), 0);
    ASSERT_EQ(community_net_url_allowed("https://"), 0);
    ASSERT_EQ(community_net_url_allowed("https:///path"), 0);
    ASSERT_EQ(community_net_url_allowed("halostats.cc"), 0);
    ASSERT_EQ(community_net_url_allowed(""), 0);
    ASSERT_EQ(community_net_url_allowed(NULL), 0);

    /* 3. stats_url_is_safe */
    ASSERT_EQ(stats_url_is_safe("https://halostats.cc/api/stats"), 1);
    ASSERT_EQ(stats_url_is_safe("http://127.0.0.1:8787/api/stats"), 1);
    ASSERT_EQ(stats_url_is_safe("http://localhost/api/stats"), 1);
    ASSERT_EQ(stats_url_is_safe("http://halostats.cc/api/stats"), 0);
    ASSERT_EQ(stats_url_is_safe("http://127.0.0.1.attacker/api/stats"), 0);
    ASSERT_EQ(stats_url_is_safe("http://localhost.attacker/api/stats"), 0);
    ASSERT_EQ(stats_url_is_safe("ftp://halostats.cc/api/stats"), 0);
    ASSERT_EQ(stats_url_is_safe(""), 0);

    return 0;
}
"""


WINHTTP_HARNESS_C = r"""
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "security_winhttp.inc"

#define ASSERT_EQ(a, b) do { \
    int _a = (int)(a), _b = (int)(b); \
    if (_a != _b) { fprintf(stderr, "line %d: %d != %d\n", __LINE__, _a, _b); return 1; } \
} while (0)

int main(void)
{
    wchar_t host[256], path[768];
    char base_path[128];
    INTERNET_PORT port = 0;
    int is_https = 0;

    /* 1. v4_parse_base_url & v4_url_is_safe_http */
    ASSERT_EQ(v4_url_is_safe_http("https://halostats.cc"), 1);
    ASSERT_EQ(v4_url_is_safe_http("http://127.0.0.1:8787"), 1);
    ASSERT_EQ(v4_url_is_safe_http("http://localhost:8080/v1"), 1);
    ASSERT_EQ(v4_url_is_safe_http("http://evil.example"), 0);
    ASSERT_EQ(v4_url_is_safe_http("http://localhost.evil.example"), 0);
    ASSERT_EQ(v4_url_is_safe_http("halostats.cc"), 0);

    ASSERT_EQ(v4_parse_base_url("https://halostats.cc", host, 256, &port, &is_https, base_path, sizeof(base_path)), 1);
    ASSERT_EQ(is_https, 1);
    ASSERT_EQ(v4_parse_base_url("http://127.0.0.1:8787", host, 256, &port, &is_https, base_path, sizeof(base_path)), 1);
    ASSERT_EQ(is_https, 0);
    ASSERT_EQ(port, 8787);
    ASSERT_EQ(v4_parse_base_url("http://localhost:8080", host, 256, &port, &is_https, base_path, sizeof(base_path)), 1);
    ASSERT_EQ(v4_parse_base_url("http://evil.example", host, 256, &port, &is_https, base_path, sizeof(base_path)), 0);
    ASSERT_EQ(v4_parse_base_url("http://localhost.evil.com", host, 256, &port, &is_https, base_path, sizeof(base_path)), 0);
    ASSERT_EQ(v4_parse_base_url("halostats.cc", host, 256, &port, &is_https, base_path, sizeof(base_path)), 0);
    ASSERT_EQ(v4_parse_base_url("ftp://halostats.cc", host, 256, &port, &is_https, base_path, sizeof(base_path)), 0);

    /* 2. pw_crack_url */
    ASSERT_EQ(pw_crack_url("https://halostats.cc/api/packs", host, 256, &port, path, 768, &is_https), 1);
    ASSERT_EQ(is_https, 1);
    ASSERT_EQ(port, INTERNET_DEFAULT_HTTPS_PORT);
    ASSERT_EQ(pw_crack_url("http://127.0.0.1:8787/api/packs", host, 256, &port, path, 768, &is_https), 1);
    ASSERT_EQ(is_https, 0);
    ASSERT_EQ(port, 8787);
    ASSERT_EQ(pw_crack_url("http://localhost/api/packs", host, 256, &port, path, 768, &is_https), 1);
    ASSERT_EQ(pw_crack_url("http://evil.example/api/packs", host, 256, &port, path, 768, &is_https), 0);
    ASSERT_EQ(pw_crack_url("http://127.0.0.1.evil.com/api/packs", host, 256, &port, path, 768, &is_https), 0);
    ASSERT_EQ(pw_crack_url("ftp://halostats.cc/pack.ofpack", host, 256, &port, path, 768, &is_https), 0);

    return 0;
}
"""


def test_loader_static_hardening() -> None:
    loader_txt = (ROOT / "port/faberlite_sdk/faber_lite_loader.c").read_text(encoding="utf-8")
    assert "LoadLibraryA(" not in loader_txt, "Unqualified LoadLibraryA CWD hijacking vector must not exist"
    assert "LOAD_WITH_ALTERED_SEARCH_PATH" in loader_txt
    assert "fl_pid_is_digits" in loader_txt


def test_redirect_downgrade_disabled_everywhere() -> None:
    for rel in (
        "port/faberlite/faber_lite_dll.c",
        "port/fabersuite/fs_faberlive.c",
        "port/fabersuite/fs_pack_workshop.c",
        "port/fabersuite/fs_social_v4.c",
        "port/fabersuite/fs_updater.c",
    ):
        txt = (ROOT / rel).read_text(encoding="utf-8")
        assert "WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP" in txt, (
            f"Missing HTTPS->HTTP redirect downgrade protection in {rel}"
        )


def test_common_security_helpers_c(tmp_path: Path) -> None:
    loader_src = (ROOT / "port/faberlite_sdk/faber_lite_loader.c").read_text(encoding="utf-8")
    net_src = (ROOT / "port/linux/src/community_net.c").read_text(encoding="utf-8")
    stats_src = (ROOT / "port/linux/game/firefight_stats.c").read_text(encoding="utf-8")

    extracted = "\n".join([
        function(loader_src, "fl_pid_is_digits"),
        function(net_src, "community_net_has_prefix_ci"),
        function(net_src, "community_net_url_allowed"),
        function(stats_src, "stats_url_has_prefix_ci"),
        function(stats_src, "stats_url_is_safe"),
    ]) + "\n"
    (tmp_path / "security_common.inc").write_text(extracted, encoding="utf-8")
    harness_src = tmp_path / "security_common_test.c"
    harness_src.write_text(COMMON_HARNESS_C, encoding="utf-8")

    exe = mcc_test_support.compile_tool(tmp_path, [harness_src])
    res = subprocess.run([str(exe)], capture_output=True, text=True, check=False)
    assert res.returncode == 0, f"stdout={res.stdout}\nstderr={res.stderr}"


@pytest.mark.skipif(sys.platform != "win32", reason="WinHTTP URL cracking test runs on Windows")
def test_winhttp_url_hardening_c(tmp_path: Path) -> None:
    v4_src = (ROOT / "port/fabersuite/fs_social_v4.c").read_text(encoding="utf-8")
    pw_src = (ROOT / "port/fabersuite/fs_pack_workshop.c").read_text(encoding="utf-8")

    extracted = "\n".join([
        function(v4_src, "v4_ascii_ci_prefix"),
        function(v4_src, "v4_url_is_safe_http"),
        function(v4_src, "v4_parse_base_url"),
        function(pw_src, "pw_crack_url"),
    ]) + "\n"
    (tmp_path / "security_winhttp.inc").write_text(extracted, encoding="utf-8")
    harness_src = tmp_path / "security_winhttp_test.c"
    harness_src.write_text(WINHTTP_HARNESS_C, encoding="utf-8")

    exe = mcc_test_support.compile_tool(tmp_path, [harness_src], extra_flags=("-lwinhttp",))
    res = subprocess.run([str(exe)], capture_output=True, text=True, check=False)
    assert res.returncode == 0, f"stdout={res.stdout}\nstderr={res.stderr}"


def test_faber_game_hooks_abi(tmp_path: Path) -> None:
    hooks_harness = r"""
#include <stdio.h>
#include <string.h>
#include "faber_game_hooks.h"

#define ASSERT_EQ(a, b) do { \
    int _a = (int)(a), _b = (int)(b); \
    if (_a != _b) { fprintf(stderr, "line %d: %d != %d\n", __LINE__, _a, _b); return 1; } \
} while (0)

static int stub_monitor(void) { return 1; }
static unsigned char stub_firefight(void) { return 1; }
static long stub_resolve(uint32_t group_tag, char const *tag_path, uint32_t *out_actual_group)
{
    (void)tag_path;
    if (out_actual_group) *out_actual_group = group_tag + 1u;
    return 42L;
}

int main(void)
{
    struct faber_game_hooks bad = { 0 }, good = { 0 };
    char buf[64];
    uint32_t actual = 0u;

    faber_game_hooks_reset();
    ASSERT_EQ(strcmp(faber_hook_game_id(), "opence"), 0);
    ASSERT_EQ(strcmp(faber_hook_data_dir(), "."), 0);
    ASSERT_EQ(faber_hook_monitor_mode_active(), 0);
    ASSERT_EQ(faber_hook_firefight_active(), 0);
    ASSERT_EQ((int)faber_hook_resolve_engine_tag(0x7363656Eu, "x", &actual), -1);
    ASSERT_EQ((int)actual, (int)0x7363656Eu);

    ASSERT_EQ(faber_game_hooks_register(NULL), 0);
    bad.abi_version = FABER_GAME_HOOKS_VERSION + 1U;
    ASSERT_EQ(faber_game_hooks_register(&bad), 0);

    good.abi_version = FABER_GAME_HOOKS_VERSION;
    good.game_id = "fabercore";
    good.data_dir = "Faber_data";
    good.monitor_mode_active = stub_monitor;
    good.firefight_active = stub_firefight;
    good.resolve_engine_tag = stub_resolve;
    ASSERT_EQ(faber_game_hooks_register(&good), 1);

    ASSERT_EQ(strcmp(faber_hook_game_id(), "fabercore"), 0);
    ASSERT_EQ(strcmp(faber_hook_data_dir(), "Faber_data"), 0);
    ASSERT_EQ(faber_hook_monitor_mode_active(), 1);
    ASSERT_EQ(faber_hook_firefight_active(), 1);
    ASSERT_EQ((int)faber_hook_resolve_engine_tag(10u, "x", &actual), 42);
    ASSERT_EQ((int)actual, 11);
    ASSERT_EQ(faber_hook_get_armor_line(buf, sizeof(buf)), 0);

    faber_game_hooks_reset();
    ASSERT_EQ(faber_hook_monitor_mode_active(), 0);
    return 0;
}
"""
    (tmp_path / "faber_game_hooks.h").write_text(
        (ROOT / "port/linux/include/faber_game_hooks.h").read_text(encoding="utf-8"), encoding="utf-8"
    )
    (tmp_path / "faber_game_hooks.c").write_text(
        (ROOT / "port/linux/game/faber_game_hooks.c").read_text(encoding="utf-8"), encoding="utf-8"
    )
    harness_src = tmp_path / "hooks_test.c"
    harness_src.write_text(hooks_harness, encoding="utf-8")
    exe = mcc_test_support.compile_tool(tmp_path, [harness_src, tmp_path / "faber_game_hooks.c"])
    res = subprocess.run([str(exe)], capture_output=True, text=True, check=False)
    assert res.returncode == 0, f"stdout={res.stdout}\nstderr={res.stderr}"


def test_halostats_and_native_security_regressions():
    headers_txt = (ROOT / "web/faberlive/_headers").read_text(encoding="utf-8")
    assert "script-src 'self';" in headers_txt
    assert "object-src 'none'" in headers_txt
    assert "script-src 'self' 'unsafe-inline'" not in headers_txt

    app_js = (ROOT / "web/faberlive/app.js").read_text(encoding="utf-8")
    assert "onclick=" not in app_js.lower()

    sec_js = (ROOT / "web/faberlive/functions/_lib/security.js").read_text(encoding="utf-8")
    assert '"Access-Control-Allow-Origin": "*"' not in sec_js
    assert '"Access-Control-Allow-Origin": "https://halostats.cc"' in sec_js
    assert "SESSION_TTL_SEC" in sec_js
    assert "export async function checkRateLimit(" in sec_js
    assert "effExp <= ts" in sec_js

    events_js = (ROOT / "web/faberlive/functions/api/events.js").read_text(encoding="utf-8")
    assert '"Access-Control-Allow-Origin": "*"' not in events_js

    stats_js = (ROOT / "web/faberlive/functions/api/stats.js").read_text(encoding="utf-8")
    assert 'verifyRes.mode !== "legacy" ? String(body.link_code' in stats_js
    assert "checkRateLimit(env.DB || null, `auth:login:ip:" in stats_js
    assert "checkRateLimit(env.DB || null, `auth:code:ip:" in stats_js
    assert "checkRateLimit(env.DB || null, `auth:reset:ip:" in stats_js
    assert "Signed request headers required for linked Spartan profile." in stats_js
    assert "Signed game client required for multi-game stats." in stats_js

    fileshare_js = (ROOT / "web/faberlive/functions/api/fileshare.js").read_text(encoding="utf-8")
    assert "checkRateLimit(db, `fs:up:" in fileshare_js

    saves_js = (ROOT / "web/faberlive/functions/api/saves.js").read_text(encoding="utf-8")
    assert "checkRateLimit(db, `saves:push:" in saves_js

    editions_c = (ROOT / "port/fabersuite/fs_editions.c").read_text(encoding="utf-8")
    assert "free(comp);\n\t\tcomp = NULL;\n\n\t\tif (snprintf(out_part" in editions_c
    assert "free(comp); free(raw); free(cd_buf); fclose(zf);\n\t\t\trm_tree_partial(partial_dir);\n\t\t\tif (err_buf) snprintf(err_buf, err_sz, \"Archive path too long\");" not in editions_c

    modals_c = (ROOT / "port/fabersuite/fs_hub_modals.c").read_text(encoding="utf-8")
    assert '_strnicmp(br->third_party_url, "https://", 8) == 0' in modals_c
