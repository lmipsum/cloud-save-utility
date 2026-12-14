// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * webMAN MOD's proxy, which runs the XMB rows webMAN adds, and the view the launcher loads it as
 * while the app's proxy holds idle_plugin's place with webMAN out of its slot (proxy_forward.h).
 */

#ifndef CSU_WEBMAN_PROXY_H
#define CSU_WEBMAN_PROXY_H

/** Where webMAN MOD installs its proxy (webMAN-MOD's WM_RES_PATH "/wm_proxy.sprx"). */
#define WEBMAN_PROXY_SPRX "/dev_hdd0/tmp/wm_res/wm_proxy.sprx"
/** The view webMAN's proxy is loaded as, beside the app's proxy in idle_plugin's place. */
#define WEBMAN_PROXY_VIEW "csu_wm_proxy"

#endif
