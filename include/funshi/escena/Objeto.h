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
#ifndef FUNSHI_ESCENA_OBJETO_H
#define FUNSHI_ESCENA_OBJETO_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "funshi/escena/Bytes.h"
#include "funshi/escena/Componentes.h"
#include "funshi/escena/Resultado.h"

namespace funshi::escena {

constexpr std::size_t kLargoNombre = 25;       // slot legacy en disco
constexpr std::size_t kLargoNombreMaximo = 256;  // buffer maximo (255 bytes + NUL)

enum class FormatoObjeto : std::uint32_t {
    V1 = 1u,
    FOB2 = 2u,
};

struct ComponenteOpaco {
    std::string nombreTipo;
    Bytes payload;
};

// Un objeto de la escena, tal como lo guarda Scene/ObjectN<id>.db.
struct Objeto {
    FormatoObjeto formato = FormatoObjeto::V1;
    std::optional<Transform> transformOrigen;
    bool activo = true;
    std::int32_t id = 0;
    std::int32_t tam = 1;
    // Los 25 bytes del nombre legacy (para compatibilidad exacta con v1).
    std::array<char, kLargoNombre> nombreCrudo{};
    // Nombre completo UTF-8 (hasta 255 bytes). Si supera 24 bytes se persiste
    // en el bloque NAM1 de FOB2.
    std::string nombreExtendido;
    std::vector<Componente> componentes;

    // Componentes desconocidos en formato v1 (bloque opaco sin tamano).
    std::uint64_t cantidadOpacos = 0;
    Bytes bytesOpacos;
    std::string primerTipoOpaco;

    // Componentes desconocidos individuales en formato FOB2 (con framing).
    std::vector<ComponenteOpaco> opacosFob2;

    std::string tag = "Untagged";

    std::string nombre() const;
    // Cambia el nombre (hasta 255 bytes; actualiza nombreCrudo con el prefijo
    // legacy de 24 bytes y activa FOB2 si supera 24 bytes).
    void ponerNombre(const std::string& nombre);

    bool tieneOpacos() const noexcept { return cantidadOpacos > 0 || !opacosFob2.empty(); }

    // Busca el primer componente de un tipo. Nullptr si no esta.
    Componente* buscar(const std::string& tipo);
    const Componente* buscar(const std::string& tipo) const;
    template <class T>
    T* datos() {
        for (Componente& c : componentes)
            if (auto* d = std::get_if<T>(&c.datos)) return d;
        return nullptr;
    }
    template <class T>
    const T* datos() const {
        for (const Componente& c : componentes)
            if (const auto* d = std::get_if<T>(&c.datos)) return d;
        return nullptr;
    }
    // Agrega un componente al final de los que la biblioteca conoce (antes de
    // los opacos). El orden no importa al motor.
    Componente& agregar(DatosComponente datos);
    // Quita el primer componente de un tipo. False si no estaba.
    bool quitar(const std::string& tipo);

    // Copia el Transform del objeto en la copia que guarda cada collider,
    // como hace el motor al guardar.
    void sincronizarColliders();
};

// Lee un ObjectN<id>.db.
Resultado<Objeto> leerObjeto(const std::uint8_t* datos, std::size_t tamano);
inline Resultado<Objeto> leerObjeto(const Bytes& datos) {
    return leerObjeto(datos.data(), datos.size());
}
// Escribe un ObjectN<id>.db respetando `objeto.formato` (V1 o FOB2).
Bytes escribirObjeto(const Objeto& objeto);
// Escribe un ObjectN<id>.db siempre en formato FOB2 (con NAM1 si nombre > 24).
Bytes escribirObjetoFob2(const Objeto& objeto);

// Rutas de assets de los componentes (Model, Material, SpriteRenderer,
// AudioSource y Script). El motor las guarda en el .db relativas a la raiz de
// assets y las absolutiza al leer; la biblioteca hace lo mismo para que en
// memoria haya las mismas rutas que en el editor. Con la raiz vacia no cambian.
void absolutizarRutasDeAssets(Objeto& objeto, const std::string& raizAssets);
void relativizarRutasDeAssets(Objeto& objeto, const std::string& raizAssets);

// Objeto nuevo con los valores por defecto del motor (activo, tam 1, un
// Transform y tag "Untagged").
Objeto objetoNuevo(std::int32_t id, const std::string& nombre);

}  // namespace funshi::escena

#endif
