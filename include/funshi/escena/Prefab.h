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
#ifndef FUNSHI_ESCENA_PREFAB_H
#define FUNSHI_ESCENA_PREFAB_H

#include "funshi/escena/Bytes.h"
#include "funshi/escena/Escena.h"
#include "funshi/escena/Resultado.h"

namespace funshi::escena {

// Archivo .prefab del motor (Prefab.cpp): un objeto con sus hijos, sin
// TransformOrigin y con prefijos de 4 bytes en los nombres de componente.
//
// Error si algun objeto del arbol no se pudo cargar o tiene componentes que
// la biblioteca no conoce: sus bytes opacos traen prefijos de 8 bytes y no se
// pueden pasar al formato del prefab.
// Con `raizAssets`, las rutas de assets se guardan relativas a ella, como el
// motor; al leer se vuelven a absolutizar.
Resultado<Bytes> escribirPrefab(const NodoEscena& nodo, const std::string& raizAssets = {},
                                std::uint32_t version = 0);

// Lee un .prefab. Como el motor al instanciar, los objetos vuelven con id 0
// (Escena::insertar les da uno libre).
Resultado<NodoEscena> leerPrefab(const Bytes& datos, const std::string& raizAssets = {});

}  // namespace funshi::escena

#endif
