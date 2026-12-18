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

constexpr std::uint32_t kMarcaFob2 = 0x32424F46u;  // "FOB2"
constexpr std::uint32_t kVersionFob2 = 2u;
constexpr std::uint32_t kFlagNombreExtendido = 1u << 0;
constexpr std::uint32_t kMaxComponentesFob2 = 4096u;
constexpr std::uint32_t kMaxPayloadFob2 = 16u * 1024u * 1024u;

constexpr std::uint32_t kMarcaTag = 0x31474154u;  // "TAG1"
constexpr std::uint32_t kVersionTag = 1u;
constexpr std::uint32_t kMarcaNombre = 0x314D414Eu;  // "NAM1"
constexpr std::uint32_t kVersionNombre = 1u;

std::size_t buscarTrailer(const std::uint8_t* datos, std::size_t desde, std::size_t tamano) {
    if (tamano < desde + 12) return tamano;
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

Resultado<Objeto> leerObjetoFob2(Lector& in) {
    Objeto o;
    o.formato = FormatoObjeto::FOB2;
    const std::uint32_t magic = in.u32();
    const std::uint32_t version = in.u32();
    const std::uint32_t flags = in.u32();
    (void)flags;
    if (!in.ok() || magic != kMarcaFob2 || version < 2u) {
        return Resultado<Objeto>::fallo("cabecera FOB2 invalida");
    }

    const std::uint8_t tieneTransform = in.u8();
    if (!in.ok()) return Resultado<Objeto>::fallo(in.error());
    if (tieneTransform != 0u) {
        const std::uint32_t largoTipo = in.u32();
        if (!in.ok() || largoTipo == 0 || largoTipo > limites::kNombre)
            return Resultado<Objeto>::fallo("tipo de TransformOrigin invalido");
        std::string tipo(largoTipo, '\0');
        in.crudo(tipo.data(), largoTipo);
        const std::uint32_t tamPayload = in.u32();
        if (!in.ok() || tamPayload > kMaxPayloadFob2)
            return Resultado<Objeto>::fallo("tamano de TransformOrigin invalido");
        if (tipo != "TransformOrigin")
            return Resultado<Objeto>::fallo("atributo heredado desconocido '" + tipo + "'");
        const std::size_t inicioPayload = in.posicion();
        if (inicioPayload + tamPayload > in.tamano())
            return Resultado<Objeto>::fallo("TransformOrigin truncado");
        Lector sub(in.datos() + inicioPayload, tamPayload);
        o.transformOrigen = leerTransform(sub);
        if (!sub.ok()) return Resultado<Objeto>::fallo("TransformOrigin: " + sub.error());
        in.irA(inicioPayload + tamPayload);
    }

    o.activo = in.booleano();
    o.id = in.i32();
    o.tam = in.i32();
    in.crudo(o.nombreCrudo.data(), kLargoNombre);
    o.nombreCrudo[kLargoNombre - 1] = '\0';

    const std::uint32_t cantidad = in.u32();
    if (!in.ok()) return Resultado<Objeto>::fallo(in.error());
    if (cantidad > kMaxComponentesFob2) {
        return Resultado<Objeto>::fallo("cantidad de componentes invalida (" +
                                        std::to_string(cantidad) + ")");
    }

    for (std::uint32_t i = 0; i < cantidad; ++i) {
        const std::uint32_t largo = in.u32();
        if (!in.ok() || largo == 0 || largo > limites::kNombre) {
            return Resultado<Objeto>::fallo("nombre de componente invalido en FOB2");
        }
        std::string nombreTipo(largo, '\0');
        in.crudo(nombreTipo.data(), largo);
        const std::uint32_t tamPayload = in.u32();
        if (!in.ok() || tamPayload > kMaxPayloadFob2) {
            return Resultado<Objeto>::fallo("tamano de payload invalido en componente " + nombreTipo);
        }
        const std::size_t inicioPayload = in.posicion();
        if (inicioPayload + tamPayload > in.tamano()) {
            return Resultado<Objeto>::fallo("payload truncado en componente " + nombreTipo);
        }

        Componente c;
        c.nombreTipo = nombreTipo;
        if (!componentePorDefecto(nombreTipo, c.datos)) {
            ComponenteOpaco op;
            op.nombreTipo = nombreTipo;
            op.payload.assign(in.datos() + inicioPayload,
                              in.datos() + inicioPayload + tamPayload);
            if (o.primerTipoOpaco.empty()) o.primerTipoOpaco = nombreSimpleTipo(nombreTipo);
            o.opacosFob2.push_back(std::move(op));
            in.irA(inicioPayload + tamPayload);
            continue;
        }
        Lector sub(in.datos() + inicioPayload, tamPayload);
        leerDatos(sub, c.datos);
        if (!sub.ok()) {
            return Resultado<Objeto>::fallo("componente " + c.tipo() + ": " + sub.error());
        }
        o.componentes.push_back(std::move(c));
        in.irA(inicioPayload + tamPayload);
    }

    o.tag = "Untagged";
    if (!in.fin()) {
        const std::uint32_t marca = in.u32();
        const std::uint32_t ver = in.u32();
        const std::uint32_t largo = in.u32();
        if (!in.ok() || marca != kMarcaTag || ver != kVersionTag || largo == 0 ||
            largo > limites::kTag) {
            return Resultado<Objeto>::fallo("tag invalido al final del objeto FOB2");
        }
        std::string tag(largo, '\0');
        in.crudo(tag.data(), largo);
        if (!in.ok()) return Resultado<Objeto>::fallo("tag truncado");
        o.tag = std::move(tag);
    }

    if (!in.fin()) {
        const std::uint32_t nMarca = in.u32();
        const std::uint32_t nVer = in.u32();
        const std::uint32_t nLargo = in.u32();
        if (!in.ok() || nMarca != kMarcaNombre || nVer != kVersionNombre ||
            nLargo == 0 || nLargo >= kLargoNombreMaximo) {
            return Resultado<Objeto>::fallo("bloque NAM1 invalido al final del objeto FOB2");
        }
        std::string nombreExt(nLargo, '\0');
        in.crudo(nombreExt.data(), nLargo);
        if (!in.ok()) return Resultado<Objeto>::fallo("bloque NAM1 truncado");
        o.ponerNombre(nombreExt);
        if (!in.fin()) {
            return Resultado<Objeto>::fallo("sobran " + std::to_string(in.restante()) +
                                            " bytes despues de NAM1");
        }
    }
    return o;
}

Bytes escribirObjetoV1(const Objeto& o) {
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

}  // namespace

std::string Objeto::nombre() const {
    if (!nombreExtendido.empty()) return nombreExtendido;
    const auto fin = std::find(nombreCrudo.begin(), nombreCrudo.end(), '\0');
    return std::string(nombreCrudo.begin(), fin);
}

void Objeto::ponerNombre(const std::string& nuevo) {
    const std::size_t nTotal = std::min(nuevo.size(), kLargoNombreMaximo - 1);
    nombreExtendido.assign(nuevo.data(), nTotal);
    nombreCrudo.fill('\0');
    const std::size_t nLegacy = std::min(nTotal, kLargoNombre - 1);
    if (nLegacy > 0) std::memcpy(nombreCrudo.data(), nuevo.data(), nLegacy);
    if (nTotal > kLargoNombre - 1) formato = FormatoObjeto::FOB2;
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
    if (tamano >= 12 && datos[0] == 'F' && datos[1] == 'O' && datos[2] == 'B' && datos[3] == '2') {
        Lector inFob2(datos, tamano);
        return leerObjetoFob2(inFob2);
    }

    Lector in(datos, tamano);
    Objeto o;
    o.formato = FormatoObjeto::V1;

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

Bytes escribirObjetoFob2(const Objeto& original) {
    Objeto o = original;
    o.sincronizarColliders();

    const std::string nombreCompleto = o.nombre();
    const bool nombreLargo = nombreCompleto.size() > kLargoNombre - 1;
    const std::uint32_t flags = nombreLargo ? kFlagNombreExtendido : 0u;

    Escritor out;
    out.u32(kMarcaFob2);
    out.u32(kVersionFob2);
    out.u32(flags);

    out.u8(o.transformOrigen.has_value() ? 1u : 0u);
    if (o.transformOrigen) {
        out.cadena32("TransformOrigin");
        Escritor sub;
        escribirTransform(sub, *o.transformOrigen);
        const Bytes payload = sub.tomar();
        out.u32(static_cast<std::uint32_t>(payload.size()));
        out.crudo(payload);
    }

    out.booleano(o.activo);
    out.i32(o.id);
    out.i32(o.tam);
    std::array<char, kLargoNombre> legacy{};
    const std::size_t nLegacy = std::min(nombreCompleto.size(), kLargoNombre - 1);
    if (nLegacy > 0) std::memcpy(legacy.data(), nombreCompleto.data(), nLegacy);
    out.crudo(legacy.data(), kLargoNombre);

    const std::uint32_t totalComp =
        static_cast<std::uint32_t>(o.componentes.size() + o.opacosFob2.size());
    out.u32(totalComp);
    for (const Componente& c : o.componentes) {
        out.cadena32(c.nombreTipo.empty() ? std::string(nombreTipoDe(c.datos)) : c.nombreTipo);
        Escritor sub;
        escribirDatos(sub, c.datos);
        const Bytes payload = sub.tomar();
        out.u32(static_cast<std::uint32_t>(payload.size()));
        out.crudo(payload);
    }
    for (const ComponenteOpaco& op : o.opacosFob2) {
        out.cadena32(op.nombreTipo);
        out.u32(static_cast<std::uint32_t>(op.payload.size()));
        out.crudo(op.payload);
    }

    const std::string tag = o.tag.empty() ? std::string("Untagged") : o.tag;
    out.u32(kMarcaTag);
    out.u32(kVersionTag);
    out.u32(static_cast<std::uint32_t>(tag.size()));
    out.crudo(tag.data(), tag.size());

    if (nombreLargo) {
        out.u32(kMarcaNombre);
        out.u32(kVersionNombre);
        out.u32(static_cast<std::uint32_t>(nombreCompleto.size()));
        out.crudo(nombreCompleto.data(), nombreCompleto.size());
    }
    return out.tomar();
}

Bytes escribirObjeto(const Objeto& original) {
    Objeto o = original;
    o.sincronizarColliders();
    if (o.formato == FormatoObjeto::FOB2 || o.nombre().size() > kLargoNombre - 1 ||
        !o.opacosFob2.empty()) {
        return escribirObjetoFob2(o);
    }
    return escribirObjetoV1(o);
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
        } else if (auto* img = std::get_if<ImagenUI>(&c.datos)) {
            f(img->rutaTextura);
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
