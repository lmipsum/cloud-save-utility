// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/SignInFlow.h"

#include "app/ListsFolder.h"
#include "app/Messages.h"
#include "app/UserSignIn.h"

#include <string>

#include <sys/systime.h>

Notice SignIn(const AppServices &services, UserSave &save, Config &config)
{
    GoogleDeviceAuth &auth = services.auth;
    SyncDialog &dialog = services.dialog;
    dialog.ShowWaiting("Asking Google for a sign-in code...");
    const std::string code = auth.Start();
    if (code.empty())
    {
        return Problem("Cannot reach Google. Check the network.");
    }
    if (dialog.WaitingClosed())
    {
        return Result("Sign-in cancelled.");
    }
    if (!dialog.ShowWaiting("On a phone or computer, open " + auth.VerificationUrl() +
                            " and enter this code:\n\n" + code))
    {
        return Result("Sign-in cancelled.");
    }
    GoogleDeviceAuth::Status status = GoogleDeviceAuth::Pending;
    while (status == GoogleDeviceAuth::Pending)
    {
        // Google asks for seconds between polls; the user should not wait that long to go back.
        for (unsigned int waited = 0; waited < auth.PollIntervalSeconds() * microsecondsPerSecond;
             waited += backPollMicroseconds)
        {
            if (services.closing != 0 || dialog.WaitingClosed())
            {
                dialog.Close();
                return Result("Sign-in cancelled.");
            }
            sysUsleep(backPollMicroseconds);
        }
        status = auth.Poll();
    }
    dialog.Close();
    if (status != GoogleDeviceAuth::Approved)
    {
        return Problem("The sign-in did not go through. Try again.");
    }
    if (!KeepSignIn(save, config, auth.RefreshToken()))
    {
        // Not kept, the sign-in is not this run's either: the next run would not know it.
        auth.SetRefreshToken(config.refreshToken);
        return Problem(localFileMessage);
    }
    return Result("Signed in.", "{system_plugin:msg_sigined_in}");
}

Notice SignOut(const AppServices &services, LocalStorage &storage, UserSave &save, Config &config)
{
    if (!ForgetSignIn(save, config))
    {
        return Problem(localFileMessage);
    }
    // The user's lists are gone: the folder row opens the signed-out ones, even if the user quits.
    OpenListsInFolder(storage, signedOutPlace.directory);
    services.auth.SetRefreshToken(std::string());
    return Result("Signed out.", "{system_plugin:msg_signed_out}");
}
