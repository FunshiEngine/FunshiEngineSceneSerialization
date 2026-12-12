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
#include "funshi/escena/Prefab.h"

#include <cstring>

namespace funshi::escena {

namespace {

constexpr std::uint32_t kMarcaPrefab = 0x42415250u;  // "PRAB" en little-endian
constexpr std::uint32_t kVersionPrefab = 1;
constexpr std::uint32_t kMarcaTag = 0x31474154u;
constexpr std::uint32_t kVersionTag = 1;

Estado escribirArbol(const NodoEscena& nodo, Escritor& out, const std::string& raizAssets) {
    if (!nodo.cargado())
        return Estado::fallo("el objeto " + std::to_string(nodo.objeto.id) +
                             " no se pudo cargar: " + nodo.errorCarga);
    Objeto o = nodo.objeto;
    if (o.tieneOpacos())
        return Estado::fallo("el objeto " + std::to_string(o.id) + " tiene un componente " +
                             o.primerTipoOpaco + " que la biblioteca todavia no sabe leer");
    o.sincronizarColliders();
    relativizarRutasDeAssets(o, raizAssets);

    out.booleano(o.activo);
    out.i32(o.id);
    out.i32(o.tam);
    out.crudo(o.nombreCrudo.data(), kLargoNombre);
    out.u32(kMarcaTag);
    out.u32(kVersionTag);
    out.cadena32(o.tag);

    out.u32(static_cast<std::uint32_t>(o.componentes.size()));
    for (const Componente& c : o.componentes) {
        out.cadena32(c.tipo());
        escribirDatos(out, c.datos);
    }
    out.u32(static_cast<std::uint32_t>(nodo.hijos.size()));
    for (const NodoEscena& hijo : nodo.hijos) {
        Estado estado = escribirArbol(hijo, out, raizAssets);
        if (!estado.ok()) return estado;
    }
    return Estado::correcto();
}

bool leerArbol(Lector& in, NodoEscena& nodo, std::size_t profundidad) {
    if (profundidad > limites::kProfundidad) {
        in.fallar("prefab demasiado anidado");
        return false;
    }
    Objeto& o = nodo.objeto;
    o = objetoNuevo(0, "");
    o.activo = in.booleano();
    in.i32();  // el motor descarta el id guardado
    o.tam = in.i32();
    in.crudo(o.nombreCrudo.data(), kLargoNombre);
    // Como snprintf("%s") del motor: el nombre termina en el primer '\0'.
    o.ponerNombre(o.nombre());

    // Tag: si la marca no esta, el motor vuelve atras y sigue sin tag.
    const std::size_t antesTag = in.posicion();
    const std::uint32_t marca = in.u32();
    const std::uint32_t version = in.u32();
    const std::uint32_t largo = in.u32();
    if (!in.ok()) return false;
    if (marca == kMarcaTag && version == kVersionTag && largo > 0 && largo <= limites::kTag) {
        std::string tag(largo, '\0');
        in.crudo(tag.data(), largo);
        o.tag = std::move(tag);
    } else if (marca != kMarcaTag || version != kVersionTag) {
        in.irA(antesTag);
    }

    const std::uint32_t cantidad = in.u32();
    if (!in.ok()) return false;
    if (cantidad > limites::kCantidad) {
        in.fallar("cantidad de componentes invalida en el prefab");
        return false;
    }
    for (std::uint32_t i = 0; i < cantidad; ++i) {
        const std::uint32_t largoNombre = in.u32();
        if (!in.ok()) return false;
        if (largoNombre == 0 || largoNombre > limites::kNombre) {
            in.fallar("nombre de componente invalido en el prefab");
            return false;
        }
        std::string nombreTipo(largoNombre, '\0');
        in.crudo(nombreTipo.data(), largoNombre);
        if (!in.ok()) return false;

        DatosComponente datos;
        if (!componentePorDefecto(nombreTipo, datos)) {
            in.fallar("el prefab tiene un componente " + nombreSimpleTipo(nombreTipo) +
                      " que la biblioteca todavia no sabe leer");
            return false;
        }
        leerDatos(in, datos);
        if (!in.ok()) return false;
        if (std::holds_alternative<Transform>(datos)) {
            // El objeto ya trae su Transform: se carga encima.
            *o.datos<Transform>() = std::get<Transform>(datos);
        } else {
            o.agregar(std::move(datos));
        }
    }

    const std::uint32_t hijos = in.u32();
    if (!in.ok()) return false;
    if (hijos > limites::kCantidad) {
        in.fallar("cantidad de hijos invalida en el prefab");
        return false;
    }
    for (std::uint32_t i = 0; i < hijos; ++i) {
        nodo.hijos.emplace_back();
        if (!leerArbol(in, nodo.hijos.back(), profundidad + 1)) return false;
    }
    return true;
}

void absolutizarArbol(NodoEscena& nodo, const std::string& raizAssets) {
    absolutizarRutasDeAssets(nodo.objeto, raizAssets);
    for (NodoEscena& hijo : nodo.hijos) absolutizarArbol(hijo, raizAssets);
}

}  // namespace

Resultado<Bytes> escribirPrefab(const NodoEscena& nodo, const std::string& raizAssets) {
    Escritor out;
    out.u32(kMarcaPrefab);
    out.u32(kVersionPrefab);
    Estado estado = escribirArbol(nodo, out, raizAssets);
    if (!estado.ok()) return Resultado<Bytes>::fallo(estado.error());
    return out.tomar();
}

Resultado<NodoEscena> leerPrefab(const Bytes& datos, const std::string& raizAssets) {
    Lector in(datos);
    const std::uint32_t marca = in.u32();
    const std::uint32_t version = in.u32();
    if (!in.ok() || marca != kMarcaPrefab || version != kVersionPrefab)
        return Resultado<NodoEscena>::fallo("no es un prefab del motor (marca o version)");
    NodoEscena nodo;
    if (!leerArbol(in, nodo, 0)) return Resultado<NodoEscena>::fallo("prefab: " + in.error());
    absolutizarArbol(nodo, raizAssets);
    return nodo;
}

}  // namespace funshi::escena
