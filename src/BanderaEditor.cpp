/*
    FunshiEngineSceneSerialization - Formato de escena de FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi/escena/BanderaEditor.h"

#include <filesystem>
#include <fstream>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <signal.h>
#include <sys/types.h>
#endif

namespace funshi::escena {

namespace {

bool procesoVivo(int pid) noexcept {
    if (pid <= 0) return false;
#if defined(_WIN32)
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (!h) return false;
    DWORD codigo = 0;
    const bool vivo = GetExitCodeProcess(h, &codigo) && codigo == STILL_ACTIVE;
    CloseHandle(h);
    return vivo;
#else
    if (kill(static_cast<pid_t>(pid), 0) == 0) return true;
    return errno == EPERM;
#endif
}

}  // namespace

EstadoEditor estadoEditor(const std::string& carpetaMemory) {
    namespace fs = std::filesystem;
    EstadoEditor estado;
    const fs::path ruta = fs::u8path(carpetaMemory) / ".editor_dirty";
    std::error_code ec;
    if (!fs::exists(ruta, ec) || ec) return estado;

    std::ifstream in(ruta);
    if (!in.is_open()) return estado;
    int pid = 0;
    std::string linea;
    while (std::getline(in, linea)) {
        if (linea.rfind("pid=", 0) == 0) {
            try {
                pid = std::stoi(linea.substr(4));
            } catch (...) {
                pid = 0;
            }
            break;
        }
    }
    in.close();

    if (pid > 0 && !procesoVivo(pid)) {
        fs::remove(ruta, ec);
        return estado;
    }
    estado.cambiosSinGuardar = true;
    estado.pid = pid;
    return estado;
}

}  // namespace funshi::escena
