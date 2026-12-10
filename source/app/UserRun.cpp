// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/UserRun.h"

#include "csu_paths.h"

DownloadRegistry::DownloadRegistry(LocalStorage &storage, const LauncherStatus &launcher)
    : m_request(storage, CSU_REGISTER_REQUEST), m_launcher(launcher)
{
}

void DownloadRegistry::Register(const std::string &folder)
{
    if (m_launcher.runs)
    {
        m_request.Register(folder);
    }
}

UserSyncRecords::UserSyncRecords(const UserRun &run, const LauncherStatus &launcher)
    : state(run.save), registry(run.storage, launcher)
{
    state.Load();
}

UserCloudBrowser::UserCloudBrowser(CloudStorage &cloud, const UserRun &run,
                                   const LauncherStatus &launcher, const std::string &folderId)
    : records(run, launcher), browser(cloud, records.state, run.storage, records.registry, folderId,
                                      run.savedata, run.work, run.target)
{
}
