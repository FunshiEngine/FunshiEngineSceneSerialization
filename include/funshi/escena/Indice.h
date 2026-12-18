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
#ifndef FUNSHI_ESCENA_INDICE_H
#define FUNSHI_ESCENA_INDICE_H

#include <cstdint>
#include <string>
#include <vector>

#include "funshi/escena/Resultado.h"

namespace funshi::escena {

// Arbol del indice SceneBBDDObjetos.txt: una linea "ObjectN<id>.db" por
// objeto en preorden; "=>" abre los hijos de la linea anterior y "<=" los
// cierra.
struct Nodo {
    std::int32_t id = 0;
    std::vector<Nodo> hijos;
};

struct Indice {
    // Version del indice detectada (1 = sin cabecera, 2 = # FUNSHI_SCENE_VERSION 2).
    int version = 1;
    // Vacio si el indice no tiene objetos (escena vacia).
    std::vector<Nodo> raices;
    // Lineas que el lector ignoro, igual que el motor (texto de la linea).
    std::vector<std::string> avisos;
};

Indice leerIndice(const std::string& texto);
std::string escribirIndice(const std::vector<Nodo>& raices, int version = 1);

}  // namespace funshi::escena

#endif
