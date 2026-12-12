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
#include "funshi/escena/Objeto.h"

#include "funshi/escena/Manifiesto.h"

#include <algorithm>
#include <cstring>

namespace funshi::escena {

namespace {

constexpr std::uint32_t kMarcaTag = 0x31474154u;  // "TAG1"
constexpr std::uint32_t kVersionTag = 1;

// Busca el trailer del tag al final del archivo: marca, version, largo y el
// tag, que tiene que terminar justo en el ultimo byte. Devuelve la posicion
// de la marca o `tamano` si no hay trailer.
std::size_t buscarTrailer(const std::uint8_t* datos, std::size_t desde, std::size_t tamano) {
    if (tamano < desde + 12) return tamano;
    // El tag mas largo que acepta el motor es de 1024 bytes: el trailer
    // empieza a lo sumo 12 + 1024 bytes antes del final.
    const std::size_t minimo =
        tamano > 12 + limites::kTag ? std::max(desde, tamano - 12 - limites::kTag) : desde;
    for (std::size_t p = tamano - 12; p + 1 > minimo; --p) {
        Lector l(datos + p, tamano - p);
        const std::uint32_t marca = l.u32();
        const std::uint32_t version = l.u32();
        const std::uint32_t largo = l.u32();
        if (marca == kMarcaTag && version == kVersionTag && largo > 0 && largo <= limites::kTag &&
            p + 12 + largo == tamano)
            return p;
        if (p == 0) break;
    }
    return tamano;
}

}  // namespace

std::string Objeto::nombre() const {
    const auto fin = std::find(nombreCrudo.begin(), nombreCrudo.end(), '\0');
    return std::string(nombreCrudo.begin(), fin);
}

void Objeto::ponerNombre(const std::string& nuevo) {
    nombreCrudo.fill('\0');
    const std::size_t n = std::min(nuevo.size(), kLargoNombre - 1);
    std::memcpy(nombreCrudo.data(), nuevo.data(), n);
}

Componente* Objeto::buscar(const std::string& tipo) {
    const std::string simple = nombreSimpleTipo(tipo);
    for (Componente& c : componentes)
        if (c.tipo() == simple) return &c;
    return nullptr;
}

const Componente* Objeto::buscar(const std::string& tipo) const {
    return const_cast<Objeto*>(this)->buscar(tipo);
}

Componente& Objeto::agregar(DatosComponente datos) {
    Componente c;
    c.nombreTipo = nombreTipoDe(datos);
    c.datos = std::move(datos);
    componentes.push_back(std::move(c));
    return componentes.back();
}

bool Objeto::quitar(const std::string& tipo) {
    const std::string simple = nombreSimpleTipo(tipo);
    for (auto it = componentes.begin(); it != componentes.end(); ++it) {
        if (it->tipo() == simple) {
            componentes.erase(it);
            return true;
        }
    }
    return false;
}

void Objeto::sincronizarColliders() {
    const Transform* propio = datos<Transform>();
    if (!propio) return;
    for (Componente& c : componentes) {
        if (auto* cubo = std::get_if<CubeCollider>(&c.datos)) cubo->base.transformPadre = *propio;
        if (auto* esfera = std::get_if<EsfereCollider>(&c.datos))
            esfera->base.transformPadre = *propio;
    }
}

Resultado<Objeto> leerObjeto(const std::uint8_t* datos, std::size_t tamano) {
    Lector in(datos, tamano);
    Objeto o;

    if (in.booleano()) {
        const std::string tipo = in.cadena64(limites::kNombre);
        if (in.ok() && tipo != "TransformOrigin") {
            return Resultado<Objeto>::fallo("atributo heredado desconocido '" + tipo + "'");
        }
        o.transformOrigen = leerTransform(in);
    }
    o.activo = in.booleano();
    o.id = in.i32();
    o.tam = in.i32();
    in.crudo(o.nombreCrudo.data(), kLargoNombre);

    const std::uint64_t cantidad = in.u64();
    if (!in.ok()) return Resultado<Objeto>::fallo(in.error());
    if (cantidad > limites::kCantidad)
        return Resultado<Objeto>::fallo("cantidad de componentes invalida (" +
                                        std::to_string(cantidad) + ")");

    for (std::uint64_t i = 0; i < cantidad; ++i) {
        const std::size_t inicio = in.posicion();
        const std::uint64_t largo = in.u64();
        if (!in.ok()) return Resultado<Objeto>::fallo(in.error());
        if (largo == 0 || largo > limites::kNombre)
            return Resultado<Objeto>::fallo("nombre de componente invalido (largo " +
                                            std::to_string(largo) + ", byte " +
                                            std::to_string(inicio) + ")");
        std::string nombreTipo(static_cast<std::size_t>(largo), '\0');
        in.crudo(nombreTipo.data(), nombreTipo.size());
        if (!in.ok()) return Resultado<Objeto>::fallo(in.error());

        Componente c;
        c.nombreTipo = nombreTipo;
        if (!componentePorDefecto(nombreTipo, c.datos)) {
            // Desde aca hasta el tag, bloque opaco.
            const std::size_t fin = buscarTrailer(datos, inicio, tamano);
            o.cantidadOpacos = cantidad - i;
            o.bytesOpacos.assign(datos + inicio, datos + fin);
            o.primerTipoOpaco = nombreSimpleTipo(nombreTipo);
            in.irA(fin);
            break;
        }
        leerDatos(in, c.datos);
        if (!in.ok())
            return Resultado<Objeto>::fallo("componente " + c.tipo() + ": " + in.error());
        o.componentes.push_back(std::move(c));
    }

    o.tag = "Untagged";
    if (!in.fin()) {
        const std::uint32_t marca = in.u32();
        const std::uint32_t version = in.u32();
        const std::uint32_t largo = in.u32();
        if (!in.ok() || marca != kMarcaTag || version != kVersionTag || largo == 0 ||
            largo > limites::kTag)
            return Resultado<Objeto>::fallo("tag invalido al final del objeto (byte " +
                                            std::to_string(in.posicion()) + ")");
        std::string tag(largo, '\0');
        in.crudo(tag.data(), largo);
        if (!in.ok()) return Resultado<Objeto>::fallo("tag truncado");
        o.tag = std::move(tag);
        if (!in.fin())
            return Resultado<Objeto>::fallo("sobran " + std::to_string(in.restante()) +
                                            " bytes despues del tag");
    }
    return o;
}

Bytes escribirObjeto(const Objeto& original) {
    Objeto o = original;
    o.sincronizarColliders();

    Escritor out;
    out.booleano(o.transformOrigen.has_value());
    if (o.transformOrigen) {
        out.cadena64("TransformOrigin");
        escribirTransform(out, *o.transformOrigen);
    }
    out.booleano(o.activo);
    out.i32(o.id);
    out.i32(o.tam);
    out.crudo(o.nombreCrudo.data(), kLargoNombre);
    out.u64(o.componentes.size() + o.cantidadOpacos);
    for (const Componente& c : o.componentes) {
        out.cadena64(c.nombreTipo.empty() ? std::string(nombreTipoDe(c.datos)) : c.nombreTipo);
        escribirDatos(out, c.datos);
    }
    out.crudo(o.bytesOpacos);
    const std::string tag = o.tag.empty() ? std::string("Untagged") : o.tag;
    out.u32(kMarcaTag);
    out.u32(kVersionTag);
    out.u32(static_cast<std::uint32_t>(tag.size()));
    out.crudo(tag.data(), tag.size());
    return out.tomar();
}

Objeto objetoNuevo(std::int32_t id, const std::string& nombre) {
    Objeto o;
    o.id = id;
    o.ponerNombre(nombre);
    o.agregar(Transform{});
    return o;
}

namespace {

template <class F>
void paraCadaRutaDeAsset(Objeto& objeto, F&& f) {
    for (Componente& c : objeto.componentes) {
        if (auto* m = std::get_if<Model>(&c.datos)) {
            f(m->ruta);
        } else if (auto* mat = std::get_if<Material>(&c.datos)) {
            f(mat->mapaDifuso);
            f(mat->mapaEspecular);
            f(mat->mapaNormal);
            f(mat->mapaEmision);
        } else if (auto* s = std::get_if<SpriteRenderer>(&c.datos)) {
            f(s->textura);
        } else if (auto* a = std::get_if<AudioSource>(&c.datos)) {
            f(a->clip);
        } else if (auto* sc = std::get_if<Script>(&c.datos)) {
            f(sc->ruta);
        }
    }
}

}  // namespace

void absolutizarRutasDeAssets(Objeto& objeto, const std::string& raizAssets) {
    if (raizAssets.empty()) return;
    paraCadaRutaDeAsset(objeto, [&](std::string& r) { r = absolutizarRuta(r, raizAssets); });
}

void relativizarRutasDeAssets(Objeto& objeto, const std::string& raizAssets) {
    if (raizAssets.empty()) return;
    paraCadaRutaDeAsset(objeto, [&](std::string& r) { r = relativizarRuta(r, raizAssets); });
}

}  // namespace funshi::escena
