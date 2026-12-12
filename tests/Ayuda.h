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
#ifndef FUNSHI_ESCENA_PRUEBAS_AYUDA_H
#define FUNSHI_ESCENA_PRUEBAS_AYUDA_H

#include <filesystem>
#include <random>
#include <string>

#include "funshi/escena/Bytes.h"
#include "funshi/escena/Componentes.h"

namespace ayuda {

using namespace funshi::escena;

inline Bytes bytesDe(const DatosComponente& d) {
    Escritor out;
    escribirDatos(out, d);
    return out.tomar();
}

// Escribe, vuelve a leer y compara los bytes.
inline bool idaYVuelta(const DatosComponente& d) {
    const Bytes primero = bytesDe(d);
    DatosComponente leido;
    componentePorDefecto(nombreTipoDe(d), leido);
    Lector in(primero);
    leerDatos(in, leido);
    return in.ok() && in.fin() && bytesDe(leido) == primero;
}

// Carpeta temporal que se borra al salir.
class CarpetaTemporal {
public:
    CarpetaTemporal() {
        std::random_device rd;
        ruta_ = std::filesystem::temp_directory_path() /
                ("funshi_escena_" + std::to_string(rd()) + std::to_string(rd()));
        std::filesystem::create_directories(ruta_);
    }
    ~CarpetaTemporal() {
        std::error_code ec;
        std::filesystem::remove_all(ruta_, ec);
    }
    CarpetaTemporal(const CarpetaTemporal&) = delete;
    CarpetaTemporal& operator=(const CarpetaTemporal&) = delete;
    const std::filesystem::path& ruta() const { return ruta_; }
    std::string str() const { return ruta_.u8string(); }

private:
    std::filesystem::path ruta_;
};

}  // namespace ayuda

#endif
