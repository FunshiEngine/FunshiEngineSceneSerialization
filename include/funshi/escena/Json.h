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
#ifndef FUNSHI_ESCENA_JSON_H
#define FUNSHI_ESCENA_JSON_H

#include <string>

#include <nlohmann/json.hpp>

#include "funshi/escena/Componentes.h"
#include "funshi/escena/Escena.h"
#include "funshi/escena/Objeto.h"
#include "funshi/escena/Resultado.h"

namespace funshi::escena {

// Vista JSON de la escena, pensada para herramientas (el MCP, el CLI). Las
// claves son las del CLI de FunshiEngine donde coinciden (position, rotation,
// scale, modelPath, scriptPath, className, texture, tint, halfExtents, fov,
// near, far, projection, orthoSize, pintar...).
//
// Componente: {"type": "<tipo>", ...campos}. Los floats salen con el decimal
// mas corto que vuelve al mismo float (0.1 y no 0.10000000149).

nlohmann::json componenteAJson(const Componente& componente);
// Objeto sin hijos: id, name, tag, active, tam, components y, si los hay,
// unsupportedComponents {count, firstType}.
nlohmann::json objetoAJson(const Objeto& objeto);
// Nodo con sus hijos (children). Un objeto que no se pudo leer sale con
// {"id", "loadError"}.
nlohmann::json nodoAJson(const NodoEscena& nodo, bool conHijos = true);
// Arbol compacto: {"id", "name", "children"} por nodo.
nlohmann::json jerarquiaAJson(const NodoEscena& nodo);

// Cambia solo los campos que trae `cambios` (sin "type"). Error si una clave
// no existe para ese tipo o un valor no tiene la forma esperada; en ese caso
// `datos` no cambia.
Estado aplicarJson(const nlohmann::json& cambios, DatosComponente& datos);
// Componente nuevo: {"type": ..., campos opcionales}. Lo que falta queda con
// los valores por defecto del motor.
Resultado<DatosComponente> componenteDesdeJson(const nlohmann::json& json);

// Claves que acepta un tipo, con su forma ("number", "bool", "string",
// "number[3]", ...). Objeto vacio si el tipo no esta soportado.
nlohmann::json esquemaComponente(const std::string& tipo);

}  // namespace funshi::escena

#endif
