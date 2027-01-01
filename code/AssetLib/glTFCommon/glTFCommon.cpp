/*
Open Asset Import Library (assimp)
----------------------------------------------------------------------

Copyright (c) 2006-2026, assimp team

All rights reserved.

Redistribution and use of this software in source and binary forms,
with or without modification, are permitted provided that the
following conditions are met:

* Redistributions of source code must retain the above
copyright notice, this list of conditions and the
following disclaimer.

* Redistributions in binary form must reproduce the above
copyright notice, this list of conditions and the
following disclaimer in the documentation and/or other
materials provided with the distribution.

* Neither the name of the assimp team, nor the names of its
contributors may be used to endorse or promote products
derived from this software without specific prior
written permission of the assimp team.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

----------------------------------------------------------------------
*/
#include "AssetLib/glTFCommon/glTFCommon.h"

using namespace glTFCommon::Util;

namespace glTFCommon::Util {

bool ParseDataURI(const char *const_uri, size_t uriLen, DataURI &out) {
    if (nullptr == const_uri) {
        return false;
    }

    if (const_uri[0] != 0x10) { // we already parsed this uri?
        if (strncmp(const_uri, "data:", 5) != 0) // not a data uri?
            return false;
    }

    // set defaults
    out.mediaType = "text/plain";
    out.charset = "US-ASCII";
    out.base64 = false;

    // The offsets of the parts are kept in bytes 1 to 4 of the URI itself, so each must fit in an unsigned char: a
    // header longer than that is rejected rather than wrapped to an offset outside the string.
    char *uri = const_cast<char *>(const_uri);
    auto offset = [uri](int k) { return static_cast<size_t>(static_cast<unsigned char>(uri[k])); };
    if (uri[0] != 0x10) {
        if (uriLen < 5) {
            return false;
        }
        // find the parts first, and change the string only once they are known to fit
        size_t parts[5] = { 0, 0, 0, 0, 0 };
        size_t i = 5, j;
        if (i < uriLen && uri[i] != ';' && uri[i] != ',') { // has media type?
            parts[1] = i;
            for (;i < uriLen && uri[i] != ';' && uri[i] != ','; ++i) {
                // nothing to do!
            }
        }
        while (i < uriLen && uri[i] == ';') {
            ++i;
            for (j = i; i < uriLen && uri[i] != ';' && uri[i] != ','; ++i) {
                // nothing to do!
            }

            if (i - j >= 8 && strncmp(uri + j, "charset=", 8) == 0) {
                parts[2] = j + 8;
            } else if (i - j >= 6 && strncmp(uri + j, "base64", 6) == 0) {
                parts[3] = j;
            }
        }
        const size_t headerEnd = i; // the ',' that ends the header, or the end of the URI
        if (i < uriLen) {
            parts[4] = i + 1;
        } else {
            parts[1] = parts[2] = parts[3] = 0;
            parts[4] = 5;
        }
        for (int k = 1; k <= 4; ++k) {
            if (parts[k] > 0xFF) {
                return false;
            }
        }
        // every ';' before the end of the header separates its parts: none can be within a part
        for (size_t s = 5; s < headerEnd; ++s) {
            if (uri[s] == ';') {
                uri[s] = '\0';
            }
        }
        if (headerEnd < uriLen) {
            uri[headerEnd] = '\0';
        }
        uri[0] = 0x10;
        for (int k = 1; k <= 4; ++k) {
            uri[k] = static_cast<char>(parts[k]);
        }
    }

    if (offset(1) != 0) {
        out.mediaType = uri + offset(1);
    }
    if (offset(2) != 0) {
        out.charset = uri + offset(2);
    }
    if (offset(3) != 0) {
        out.base64 = true;
    }
    out.data = uri + offset(4);
    out.dataLength = (uri + uriLen) - out.data;

    return true;
}

} // namespace glTFCommon::Uti
