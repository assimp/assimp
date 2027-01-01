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

#ifndef D3MFOPCPACKAGE_H_INC
#define D3MFOPCPACKAGE_H_INC

#include <assimp/IOSystem.hpp>
#include <memory>
#include <string>

struct aiTexture;

namespace Assimp {

class ZipArchiveIOSystem;

namespace D3MF {

struct OpcPackageRelationship {
    std::string id;
    std::string type;
    std::string target;
};

class D3MFOpcPackage {
public:
    /// @brief Constructor.
    D3MFOpcPackage( IOSystem* pIOHandler, const std::string& file );

    /// @brief Destructor.
    ~D3MFOpcPackage();

    // The package owns the archive through a raw pointer, so copying one would free it twice.
    D3MFOpcPackage(const D3MFOpcPackage &) = delete;
    D3MFOpcPackage &operator=(const D3MFOpcPackage &) = delete;

    /// @brief Will return the root stream
    /// @return The root stream
    IOStream* RootStream() const;

    /// @brief Absolute path of the root model part inside the container (production extension).
    const std::string &RootPath() const;

    /// @brief Open an arbitrary model part referenced via a production-extension path attribute.
    ///        The returned stream must be released with CloseStream(). Returns nullptr if missing.
    IOStream *OpenPart(const std::string &path);

    /// @brief Close a stream opened with OpenPart().
    /// @param stream The stream to close
    void CloseStream(IOStream *stream);

    /// @brief Strip leading slashes so an OPC absolute path matches the zip entry name.
    static std::string NormalizePath(const std::string &path);

    /// @brief Validate the package.
    bool validate();

    /// @brief Will return all embedded textures.
    const std::vector<std::unique_ptr<aiTexture>> &GetEmbeddedTextures() const;

    /// @brief Hand the embedded textures to the caller, who owns them from then on.
    ///        Until then the package frees them itself.
    std::vector<std::unique_ptr<aiTexture>> TakeEmbeddedTextures();

protected:
    std::string ReadPackageRootRelationship(IOStream* stream);
    void LoadEmbeddedTextures(IOStream *fileStream, const std::string &filename);

private:
    /// @brief Free everything the package still owns. The destructor calls this, and so does
    ///        the constructor's failure path, which the destructor does not cover.
    void FreeResources() noexcept;

    IOStream* mRootStream{nullptr};
    std::string mRootPath{};
    ZipArchiveIOSystem *mZipArchive{nullptr};
    std::vector<std::unique_ptr<aiTexture>> mEmbeddedTextures;
};

} // namespace D3MF
} // namespace Assimp

#endif // D3MFOPCPACKAGE_H_INC
