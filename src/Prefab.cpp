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

#include <algorithm>
#include <cstring>

namespace funshi::escena {

namespace {

constexpr std::uint32_t kMarcaPrefab = 0x42415250u;  // "PRAB" en little-endian
constexpr std::uint32_t kVersionPrefabMax = 3u;
constexpr std::uint32_t kMaxPayloadPrefab = 16u * 1024u * 1024u;
constexpr std::uint32_t kMarcaTag = 0x31474154u;
constexpr std::uint32_t kVersionTag = 1u;
constexpr std::uint32_t kMarcaNombre = 0x314D414Eu;  // "NAM1"
constexpr std::uint32_t kVersionNombre = 1u;

bool arbolTieneNombresLargos(const NodoEscena& nodo) {
    if (nodo.cargado() && nodo.objeto.nombre().size() > kLargoNombre - 1) return true;
    for (const NodoEscena& hijo : nodo.hijos) {
        if (arbolTieneNombresLargos(hijo)) return true;
    }
    return false;
}

Estado escribirArbol(const NodoEscena& nodo, Escritor& out, const std::string& raizAssets,
                     std::uint32_t version) {
    if (!nodo.cargado())
        return Estado::fallo("el objeto " + std::to_string(nodo.objeto.id) +
                             " no se pudo cargar: " + nodo.errorCarga);
    Objeto o = nodo.objeto;
    if (o.cantidadOpacos > 0 || (version < 2u && !o.opacosFob2.empty()))
        return Estado::fallo("el objeto " + std::to_string(o.id) + " tiene un componente " +
                             o.primerTipoOpaco + " que la biblioteca todavia no sabe leer");
    o.sincronizarColliders();
    relativizarRutasDeAssets(o, raizAssets);

    const std::string nombreCompleto = o.nombre();
    std::array<char, kLargoNombre> legacy{};
    const std::size_t nLegacy = std::min(nombreCompleto.size(), kLargoNombre - 1);
    if (nLegacy > 0) std::memcpy(legacy.data(), nombreCompleto.data(), nLegacy);

    out.booleano(o.activo);
    out.i32(o.id);
    out.i32(o.tam);
    out.crudo(legacy.data(), kLargoNombre);
    out.u32(kMarcaTag);
    out.u32(kVersionTag);
    out.cadena32(o.tag.empty() ? std::string("Untagged") : o.tag);

    if (version >= 3u) {
        const std::uint32_t nLen = static_cast<std::uint32_t>(
            std::min(nombreCompleto.size(), kLargoNombreMaximo - 1));
        out.u32(kMarcaNombre);
        out.u32(kVersionNombre);
        out.u32(nLen);
        if (nLen > 0) out.crudo(nombreCompleto.data(), nLen);
    }

    const std::uint32_t numComp = static_cast<std::uint32_t>(
        o.componentes.size() + (version >= 2u ? o.opacosFob2.size() : 0u));
    out.u32(numComp);
    for (const Componente& c : o.componentes) {
        out.cadena32(c.tipo());
        if (version >= 2u) {
            Escritor sub;
            escribirDatos(sub, c.datos);
            const Bytes payload = sub.tomar();
            out.u32(static_cast<std::uint32_t>(payload.size()));
            out.crudo(payload);
        } else {
            escribirDatos(out, c.datos);
        }
    }
    if (version >= 2u) {
        for (const ComponenteOpaco& op : o.opacosFob2) {
            out.cadena32(op.nombreTipo);
            out.u32(static_cast<std::uint32_t>(op.payload.size()));
            out.crudo(op.payload);
        }
    }
    out.u32(static_cast<std::uint32_t>(nodo.hijos.size()));
    for (const NodoEscena& hijo : nodo.hijos) {
        Estado estado = escribirArbol(hijo, out, raizAssets, version);
        if (!estado.ok()) return estado;
    }
    return Estado::correcto();
}

bool leerArbol(Lector& in, NodoEscena& nodo, std::size_t profundidad, std::uint32_t versionPrefab) {
    if (profundidad > limites::kProfundidad) {
        in.fallar("prefab demasiado anidado");
        return false;
    }
    Objeto& o = nodo.objeto;
    o = objetoNuevo(0, "");
    if (versionPrefab >= 2u) o.formato = FormatoObjeto::FOB2;
    o.activo = in.booleano();
    in.i32();  // el motor descarta el id guardado
    o.tam = in.i32();
    in.crudo(o.nombreCrudo.data(), kLargoNombre);
    o.nombreCrudo[kLargoNombre - 1] = '\0';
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

    if (versionPrefab >= 3u) {
        const std::uint32_t nMarca = in.u32();
        const std::uint32_t nVer = in.u32();
        const std::uint32_t nLen = in.u32();
        if (!in.ok() || nMarca != kMarcaNombre || nVer != kVersionNombre ||
            nLen >= kLargoNombreMaximo) {
            in.fallar("bloque NAM1 invalido en prefab v3");
            return false;
        }
        std::string nombreExt(nLen, '\0');
        if (nLen > 0) in.crudo(nombreExt.data(), nLen);
        if (!in.ok()) return false;
        o.ponerNombre(nombreExt);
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

        std::uint32_t payloadLen = 0u;
        std::size_t inicioPayload = 0u;
        if (versionPrefab >= 2u) {
            payloadLen = in.u32();
            if (!in.ok() || payloadLen > kMaxPayloadPrefab) {
                in.fallar("tamano de payload invalido en prefab");
                return false;
            }
            inicioPayload = in.posicion();
            if (inicioPayload + payloadLen > in.tamano()) {
                in.fallar("payload truncado en prefab");
                return false;
            }
        }

        DatosComponente datos;
        if (!componentePorDefecto(nombreTipo, datos)) {
            if (versionPrefab >= 2u) {
                ComponenteOpaco op;
                op.nombreTipo = nombreTipo;
                op.payload.assign(in.datos() + inicioPayload,
                                  in.datos() + inicioPayload + payloadLen);
                if (o.primerTipoOpaco.empty()) o.primerTipoOpaco = nombreSimpleTipo(nombreTipo);
                o.opacosFob2.push_back(std::move(op));
                in.irA(inicioPayload + payloadLen);
                continue;
            }
            in.fallar("el prefab tiene un componente " + nombreSimpleTipo(nombreTipo) +
                      " que la biblioteca todavia no sabe leer");
            return false;
        }
        if (versionPrefab >= 2u) {
            Lector sub(in.datos() + inicioPayload, payloadLen);
            leerDatos(sub, datos);
            if (!sub.ok()) {
                in.fallar(sub.error());
                return false;
            }
            in.irA(inicioPayload + payloadLen);
        } else {
            leerDatos(in, datos);
            if (!in.ok()) return false;
        }
        if (std::holds_alternative<Transform>(datos)) {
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
        if (!leerArbol(in, nodo.hijos.back(), profundidad + 1, versionPrefab)) return false;
    }
    return true;
}

void absolutizarArbol(NodoEscena& nodo, const std::string& raizAssets) {
    absolutizarRutasDeAssets(nodo.objeto, raizAssets);
    for (NodoEscena& hijo : nodo.hijos) absolutizarArbol(hijo, raizAssets);
}

}  // namespace

Resultado<Bytes> escribirPrefab(const NodoEscena& nodo, const std::string& raizAssets,
                                std::uint32_t version) {
    std::uint32_t versionFinal = version;
    if (versionFinal == 0u) {
        versionFinal = arbolTieneNombresLargos(nodo) ? 3u : 1u;
    }
    if (versionFinal < 1u || versionFinal > kVersionPrefabMax) {
        return Resultado<Bytes>::fallo("version de prefab no soportada");
    }
    Escritor out;
    out.u32(kMarcaPrefab);
    out.u32(versionFinal);
    Estado estado = escribirArbol(nodo, out, raizAssets, versionFinal);
    if (!estado.ok()) return Resultado<Bytes>::fallo(estado.error());
    return out.tomar();
}

Resultado<NodoEscena> leerPrefab(const Bytes& datos, const std::string& raizAssets) {
    Lector in(datos);
    const std::uint32_t marca = in.u32();
    const std::uint32_t version = in.u32();
    if (!in.ok() || marca != kMarcaPrefab || version < 1u || version > kVersionPrefabMax)
        return Resultado<NodoEscena>::fallo("no es un prefab del motor (marca o version)");
    NodoEscena nodo;
    if (!leerArbol(in, nodo, 0, version)) return Resultado<NodoEscena>::fallo("prefab: " + in.error());
    absolutizarArbol(nodo, raizAssets);
    return nodo;
}

}  // namespace funshi::escena
