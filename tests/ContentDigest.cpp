// SPDX-License-Identifier: GPL-3.0-or-later
#include "ContentDigest.h"

#include "sync/Md5.h"

std::string ContentDigest(const std::string &content)
{
    Md5 md5;
    md5.Update(content);
    return md5.Hex();
}
