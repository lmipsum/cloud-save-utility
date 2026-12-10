// SPDX-License-Identifier: GPL-3.0-or-later
#include "image/ZlibCompress.h"

#include <zlib.h>

std::string ZlibCompress(const std::string &bytes)
{
    uLongf size = compressBound(bytes.size());
    std::string stream(size, '\0');
    if (compress2(reinterpret_cast<Bytef *>(&stream[0]), &size,
                  reinterpret_cast<const Bytef *>(bytes.data()), bytes.size(),
                  Z_BEST_COMPRESSION) != Z_OK)
    {
        return std::string();
    }
    stream.resize(size);
    return stream;
}
