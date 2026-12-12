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
#include <cstring>

#include "Prueba.h"

int main(int argc, char** argv) {
    const char* filtro = argc > 1 ? argv[1] : nullptr;
    int corridas = 0;
    for (const auto& caso : prueba::casos()) {
        if (filtro && !std::strstr(caso.nombre, filtro)) continue;
        const int antes = prueba::fallos();
        caso.cuerpo();
        ++corridas;
        std::cout << (prueba::fallos() == antes ? "ok     " : "FALLA  ") << caso.nombre << "\n";
    }
    std::cout << corridas << " pruebas, " << prueba::fallos() << " fallas\n";
    return prueba::fallos() == 0 ? 0 : 1;
}
