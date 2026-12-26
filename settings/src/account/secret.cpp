// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "secret.h"
#include <QLibrary>
#include <cstdlib>
#include <cstring>

using namespace Qt::StringLiterals;

// libcrypt is always present but its dev package is not, so it is loaded at runtime
QByteArray Secret::encrypt(QByteArray secret)
{
    using Salt = char *(*)(const char *, unsigned long, const char *, int);
    using Cipher = char *(*)(const char *, const char *, void **, int *);
    QLibrary k(u"crypt"_s, 1);
    if (!k.load())
        k.setFileNameAndVersion(u"crypt"_s, 2); // Fedora and Arch
    const auto salt = reinterpret_cast<Salt>(k.resolve("crypt_gensalt_ra"));
    const auto cipher = reinterpret_cast<Cipher>(k.resolve("crypt_ra"));
    QByteArray result;
    if (salt && cipher) {
        // Without a method the library picks the recommended one (yescrypt) with system randomness
        if (char *s = salt(nullptr, 0, nullptr, 0)) {
            void *memory = nullptr;
            int extent = 0;
            if (const char *v = cipher(secret.constData(), s, &memory, &extent); v && v[0] != '*')
                result = v;
            if (memory) {
                explicit_bzero(memory, size_t(extent));
                free(memory);
            }
            free(s);
        }
    }
    explicit_bzero(secret.data(), size_t(secret.size()));
    return result;
}
