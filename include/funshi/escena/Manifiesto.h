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
#ifndef FUNSHI_ESCENA_MANIFIESTO_H
#define FUNSHI_ESCENA_MANIFIESTO_H

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "funshi/escena/Resultado.h"

namespace funshi::escena {

struct Objeto;

// Rutas de asset de un objeto en el manifiesto SceneSceneAssets.json (port de
// EntradaAssets del motor). Al cargar la escena, una ruta no vacia del
// manifiesto tiene precedencia sobre la del .db.
struct EntradaManifiesto {
    std::string malla;
    std::array<std::string, 4> texturas;  // difusa, especular, normal, emision
    std::vector<std::string> scripts;
    std::string caraMasX, caraMenosX, caraMasY, caraMenosY, caraMasZ, caraMenosZ;
    std::string interfazHtml;
    std::vector<std::string> uiTexturas;
    std::string particulasPerfil;
    std::string particulasTextura;
    std::string animacionClip;

    bool vacia() const;
};

using Manifiesto = std::map<std::int32_t, EntradaManifiesto>;

// Lee el JSON. Error si no es un JSON valido o no tiene "assets".
Resultado<Manifiesto> leerManifiesto(const std::string& texto);
// Mismo texto que escribe el motor (JSON con sangria de 2 y salto final).
std::string escribirManifiesto(const Manifiesto& manifiesto);

// El motor guarda el manifiesto con rutas relativas a la raiz de assets del
// proyecto y las vuelve absolutas al cargar. Con `raiz` vacia no cambian.
std::string absolutizarRuta(const std::string& ruta, const std::string& raiz);
std::string relativizarRuta(const std::string& ruta, const std::string& raiz);
void absolutizarEntrada(EntradaManifiesto& entrada, const std::string& raiz);
void relativizarEntrada(EntradaManifiesto& entrada, const std::string& raiz);

// Aplica la precedencia del manifiesto a los componentes que la biblioteca
// conoce (Model, Material y Script), como ManifiestoAssets::cargar del motor.
// Devuelve cuantas rutas cambio.
int aplicarManifiesto(const EntradaManifiesto& entrada, Objeto& objeto);
// Actualiza en `entrada` las rutas que vienen de componentes que la
// biblioteca conoce; el resto (Skybox, UI, particulas, animacion) se conserva
// tal como estaba, porque esos componentes siguen opacos.
void recogerManifiesto(const Objeto& objeto, EntradaManifiesto& entrada);

}  // namespace funshi::escena

#endif
