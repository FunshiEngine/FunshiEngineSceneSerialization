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
#ifndef FUNSHI_ESCENA_ESCENA_H
#define FUNSHI_ESCENA_ESCENA_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "funshi/escena/Bytes.h"
#include "funshi/escena/Manifiesto.h"
#include "funshi/escena/Objeto.h"
#include "funshi/escena/Resultado.h"

namespace funshi::escena {

// Donde vive una escena en disco. El motor arma todo a partir de un prefijo,
// normalmente <proyecto>/Memory/Binarios/Scene:
//   <prefijo>BBDDObjetos.txt    indice
//   <prefijo>/ObjectN<id>.db    un archivo por objeto
//   <prefijo>SceneAssets.json   manifiesto de rutas de assets
struct RutasEscena {
    std::string prefijo;

    // Rutas de la escena dentro de la carpeta Memory de un proyecto.
    static RutasEscena desdeMemoria(const std::string& carpetaMemory);
    // Rutas de una escena del indice de escenas: el prefijo es relativo a
    // Memory (por ejemplo "Binarios/Escenas/<id>/Scene").
    static RutasEscena desdePrefijo(const std::string& carpetaMemory,
                                    const std::string& prefijoRelativo);

    std::string indice() const { return prefijo + "BBDDObjetos.txt"; }
    std::string directorioObjetos() const { return prefijo; }
    std::string objeto(std::int32_t id) const;
    std::string manifiesto() const { return prefijo + "SceneAssets.json"; }
};

// Un objeto de la escena con sus hijos.
struct NodoEscena {
    Objeto objeto;
    std::vector<NodoEscena> hijos;

    // Cuando el .db no se pudo leer, el nodo guarda el motivo y los bytes
    // originales (vacios si el archivo no existia). Al guardar, esos bytes se
    // escriben tal cual para no perder nada; `objeto` solo tiene el id.
    std::string errorCarga;
    Bytes bytesOriginales;
    bool archivoExistia = true;

    bool cargado() const noexcept { return errorCarga.empty(); }
};

struct OpcionesEscena {
    // Raiz de assets del proyecto (EditorConfig::raizAssets del motor). El
    // manifiesto guarda rutas relativas a ella. Vacia: las rutas del
    // manifiesto se usan tal cual.
    std::string raizAssets;
};

class Escena {
public:
    // Carga una escena. Un indice que no existe es una escena vacia. Igual que
    // el motor, un objeto que no se puede leer no impide cargar el resto: queda
    // con errorCarga y se lista en avisos().
    static Resultado<Escena> cargar(const RutasEscena& rutas, const OpcionesEscena& opciones = {});

    // Escena nueva con solo la raiz "Scene" (id 0).
    static Escena nueva(const OpcionesEscena& opciones = {});

    // Guarda la escena entera como el motor: los .db de cada objeto, borra los
    // ObjectN<id>.db que ya no estan en el arbol (nunca ObjectN0.db), y
    // reescribe el indice y el manifiesto. Cada archivo se escribe aparte y de
    // forma atomica.
    Estado guardar(const RutasEscena& rutas);

    bool vacia() const noexcept { return !raiz_.has_value(); }
    NodoEscena* raiz() { return raiz_ ? &*raiz_ : nullptr; }
    const NodoEscena* raiz() const { return raiz_ ? &*raiz_ : nullptr; }

    NodoEscena* buscar(std::int32_t id);
    const NodoEscena* buscar(std::int32_t id) const;
    // Padre de un objeto. Nullptr para la raiz o un id que no esta.
    NodoEscena* padreDe(std::int32_t id);

    // Id libre para un objeto nuevo (como SceneRegistry::siguienteIdDisponible).
    std::int32_t siguienteId() const;
    // Todos los ids en preorden.
    std::vector<std::int32_t> ids() const;

    // Crea un objeto con un Transform bajo `padre` (la raiz si no se indica).
    Resultado<NodoEscena*> crear(const std::string& nombre,
                                 std::optional<std::int32_t> padre = std::nullopt);
    // Agrega un objeto ya armado (con hijos) bajo `padre`. Si su id ya esta
    // en uso o es 0, recibe uno libre; lo mismo sus hijos.
    Resultado<NodoEscena*> insertar(NodoEscena nodo, std::optional<std::int32_t> padre = std::nullopt);
    // Mueve un objeto (con sus hijos) bajo otro padre. Error si el destino es el
    // mismo objeto o uno de sus hijos, o si se intenta mover la raiz.
    Estado mover(std::int32_t id, std::int32_t nuevoPadre);
    // Quita un objeto con todos sus hijos y lo devuelve. No se puede quitar la
    // raiz.
    Resultado<NodoEscena> quitar(std::int32_t id);

    const std::vector<std::string>& avisos() const noexcept { return avisos_; }
    const OpcionesEscena& opciones() const noexcept { return opciones_; }
    int versionFormato() const noexcept { return versionFormato_; }
    void fijarVersionFormato(int version) noexcept { versionFormato_ = version >= 2 ? 2 : 1; }

    // Entradas del manifiesto leidas al cargar, con rutas absolutas si hay
    // raiz de assets. Al guardar se conservan las rutas de los componentes que
    // la biblioteca no conoce (Skybox, interfaz, particulas, animacion).
    const Manifiesto& manifiesto() const noexcept { return manifiesto_; }

private:
    std::optional<NodoEscena> raiz_;
    std::vector<std::string> avisos_;
    OpcionesEscena opciones_;
    Manifiesto manifiesto_;
    int versionFormato_ = 1;
};

}  // namespace funshi::escena

#endif
