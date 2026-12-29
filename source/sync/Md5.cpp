// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/Md5.h"

#include "text/Hex.h"

#include <string_view>

Md5::Md5() : m_ready(false)
{
    mbedtls_md_init(&m_context);
    // The generic interface, as the console's mbedTLS 2 and a PC's mbedTLS 3 both have it.
    m_ready = mbedtls_md_setup(&m_context, mbedtls_md_info_from_type(MBEDTLS_MD_MD5), 0) == 0 &&
              mbedtls_md_starts(&m_context) == 0;
}

Md5::~Md5()
{
    mbedtls_md_free(&m_context);
}

void Md5::Update(const char *data, std::size_t size)
{
    m_ready = m_ready && mbedtls_md_update(
                             &m_context, reinterpret_cast<const unsigned char *>(data), size) == 0;
}

void Md5::Update(const std::string &data)
{
    Update(data.data(), data.size());
}

std::string Md5::Hex()
{
    unsigned char digest[16];
    if (!m_ready || mbedtls_md_finish(&m_context, digest) != 0)
    {
        return std::string();
    }
    m_ready = false;
    return HexDigits(std::string_view(reinterpret_cast<const char *>(digest), sizeof digest));
}
