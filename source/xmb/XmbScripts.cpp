// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/XmbScripts.h"

const XmbScript xmbSignInScript{"csu_signin", xmbSignIn};
const XmbScript xmbSyncScript{"csu_sync", xmbSync};
const XmbScript xmbSignOutScript{"csu_signout", xmbSignOut};
const XmbScript xmbUninstallScript{"csu_uninstall", xmbUninstall};

std::vector<XmbScript> XmbScripts()
{
    return {xmbSignInScript, xmbSyncScript, xmbSignOutScript, xmbUninstallScript};
}

std::string XmbScriptText(const XmbPlace &place, const XmbScript &script)
{
    // A copy would keep the time the lists were written, and "log" adds to the file it names.
    // The launcher plugin starts the app as its icon does, whatever game is mounted; webMAN's own
    // start goes through /app_home, which a mounted game takes
    // (https://github.com/aldostools/webMAN-MOD/blob/master/include/cmd/pad_combo_play.h). Only
    // these commands of webMAN's script language are used
    // (https://github.com/aldostools/webMAN-MOD/blob/master/include/feat/script.h), as the app's
    // proxy runs them too when webMAN MOD does not (plugin/proxy/source/xmb_script.h).
    return "del " + place.actionFile + "\nlogfile " + place.actionFile + "\nlog " + script.action +
           "\ndel " + place.launchRequest + "\nlogfile " + place.launchRequest + "\nlog launch\n";
}
