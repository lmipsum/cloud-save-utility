// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <mbedtls/md.h>

#include <cstddef>
#include <string>

/** An MD5 worked out a piece at a time, so that what it is of need never be held whole. */
class Md5
{
  public:
    Md5();
    ~Md5();
    Md5(const Md5 &) = delete;
    Md5 &operator=(const Md5 &) = delete;

    /** Adds the next bytes. */
    void Update(const char *data, std::size_t size);
    /** Adds the next bytes. */
    void Update(const std::string &data);
    /**
     * The MD5 of every byte added, the way Drive reports md5Checksum. It ends the work: bytes
     * added after are ignored, and another call gives an empty text.
     * @return the digest as lowercase hex; empty when it could not be worked out
     */
    std::string Hex();

  private:
    mbedtls_md_context_t m_context;
    bool m_ready;
};
