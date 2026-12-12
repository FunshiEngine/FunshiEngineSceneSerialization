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
#ifndef FUNSHI_ESCENA_PRUEBA_H
#define FUNSHI_ESCENA_PRUEBA_H

// Arnes minimo de pruebas: cada PRUEBA se registra sola y main() las corre.

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace prueba {

struct Caso {
    const char* nombre;
    std::function<void()> cuerpo;
};

inline std::vector<Caso>& casos() {
    static std::vector<Caso> lista;
    return lista;
}

inline int& fallos() {
    static int n = 0;
    return n;
}

struct Registro {
    Registro(const char* nombre, std::function<void()> cuerpo) {
        casos().push_back({nombre, std::move(cuerpo)});
    }
};

inline void fallar(const char* archivo, int linea, const std::string& mensaje) {
    ++fallos();
    std::cerr << archivo << ":" << linea << ": " << mensaje << "\n";
}

}  // namespace prueba

#define PRUEBA_CONCAT2(a, b) a##b
#define PRUEBA_CONCAT(a, b) PRUEBA_CONCAT2(a, b)
#define PRUEBA(nombre)                                                                 \
    static void nombre();                                                              \
    static ::prueba::Registro PRUEBA_CONCAT(registro_, nombre)(#nombre, &nombre);      \
    static void nombre()

#define VERIFICAR(cond)                                                                \
    do {                                                                               \
        if (!(cond)) ::prueba::fallar(__FILE__, __LINE__, "falla: " #cond);            \
    } while (0)

#define VERIFICAR_IGUAL(a, b)                                                          \
    do {                                                                               \
        const auto& va_ = (a);                                                         \
        const auto& vb_ = (b);                                                         \
        if (!(va_ == vb_)) {                                                           \
            std::ostringstream os_;                                                    \
            os_ << #a " == " #b " (" << va_ << " vs " << vb_ << ")";                   \
            ::prueba::fallar(__FILE__, __LINE__, os_.str());                           \
        }                                                                              \
    } while (0)

#define VERIFICAR_OK(r)                                                                \
    do {                                                                               \
        const auto& vr_ = (r);                                                         \
        if (!vr_.ok()) ::prueba::fallar(__FILE__, __LINE__, #r ": " + vr_.error());     \
    } while (0)

#endif
