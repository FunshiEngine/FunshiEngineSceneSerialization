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
#include "funshi/escena/Componentes.h"

#include <algorithm>
#include <cstring>
#include <type_traits>

namespace funshi::escena {

namespace {

// Marcas de version, iguales a las del motor.
constexpr std::uint32_t kMarcaTransform = 0x54524632u;   // "TRF2"
constexpr std::uint32_t kMarcaCamara = 0x43414D32u;      // "CAM2"
constexpr std::uint32_t kVersionCamara = 2;
constexpr std::uint32_t kMarcaRigidBody = 0x32444252u;   // "RBD2"
constexpr std::uint32_t kVersionRigidBody = 4;
// Ultima version sin los campos de v4: la que se escribe si quedan por defecto.
constexpr std::uint32_t kVersionRigidBodySinCapas = 3;
constexpr std::uint32_t kMarcaCollider = 0x324C4F43u;    // "COL2"
constexpr std::uint32_t kVersionCollider = 1;
constexpr std::uint32_t kMarcaScript = 0x31535346u;      // "FSS1"
constexpr std::uint32_t kVersionScript = 3;
constexpr std::uint32_t kMarcaPropiedadesEscena = 0x31505345u;  // "ESP1"
constexpr std::uint32_t kVersionPropiedadesEscena = 1;
constexpr std::uint32_t kLargoPropiedadesEscenaV1 = 58;
// Componentes del Canvas: todos version 1 con marca, version y largo.
constexpr std::uint32_t kMarcaCanvas = 0x31564E43u;           // "CNV1"
constexpr std::uint32_t kMarcaRectTransformUI = 0x31555452u;  // "RTU1"
constexpr std::uint32_t kMarcaImagenUI = 0x31554D49u;         // "IMU1"
constexpr std::uint32_t kMarcaPanelUI = 0x31554E50u;          // "PNU1"
constexpr std::uint32_t kMarcaTextoUI = 0x31555854u;          // "TXU1"
constexpr std::uint32_t kMarcaBotonUI = 0x31555442u;          // "BTU1"
// Efecto de pantalla: version 1 con marca, version y largo, como el Canvas.
constexpr std::uint32_t kMarcaEfectoPantalla = 0x31504645u;   // "EFP1"
// Tope de parametros por efecto: un largo danado no reserva memoria de mas.
constexpr std::uint32_t kMaxParametrosEfecto = 64;
constexpr std::uint32_t kVersionUI = 1;
constexpr char kMaterialV1[4] = {'F', 'M', 't', 'A'};
constexpr char kMaterialV2[4] = {'F', 'M', 't', 'B'};
constexpr char kMaterialV3[4] = {'F', 'M', 't', 'C'};
// v4 = v3 + un byte de banderas (bit 0: doble cara). Solo se escribe si hay
// alguna bandera: un material sin doble cara sigue saliendo en v3, identico
// byte a byte, y lo leen tambien los motores anteriores.
constexpr char kMaterialV4[4] = {'F', 'M', 't', 'D'};
constexpr char kSpriteV1[4] = {'F', 'S', 'p', '1'};
constexpr char kSpriteV2[4] = {'F', 'S', 'p', '2'};
constexpr char kCuboV2[4] = {'F', 'C', 'b', '2'};

bool siguenLos4(const Lector& in, const char (&marca)[4]) {
    char leidos[4] = {};
    return in.espiar(leidos, 4) && std::memcmp(leidos, marca, 4) == 0;
}

// ---- Transform ----

void escribirTransformImpl(Escritor& out, const Transform& t) {
    out.u32(kMarcaTransform);
    out.f32s(t.posicion, 3);
    out.f32s(t.escala, 3);
    out.f32s(t.rotacion, 4);
    out.u8(t.congelarHijos ? 1u : 0u);
}

Transform leerTransformImpl(Lector& in) {
    Transform t;
    std::uint32_t marca = 0;
    const bool nuevo = in.espiar32(marca) && marca == kMarcaTransform;
    if (nuevo) in.u32();
    in.f32s(t.posicion, 3);
    in.f32s(t.escala, 3);
    in.f32s(t.rotacion, 4);
    t.congelarHijos = nuevo ? in.u8() != 0 : false;
    return t;
}

// ---- Material ----

std::string leerRutaTextura(Lector& in) {
    // El motor descarta (y saltea) rutas de mas de 4096 bytes. La biblioteca
    // las conserva para no perder datos, con un tope generoso contra archivos
    // corruptos.
    return in.cadena32(limites::kTexto);
}

void escribirMaterial(Escritor& out, const Material& m) {
    out.crudo(m.dobleCara ? kMaterialV4 : kMaterialV3, 4);
    out.f32s(m.ambiente, 4);
    out.f32s(m.difuso, 4);
    out.f32s(m.especular, 4);
    out.f32s(m.emision, 4);
    out.f32(m.brillo);
    out.cadena32(m.mapaDifuso);
    out.cadena32(m.mapaEspecular);
    out.cadena32(m.mapaNormal);
    out.cadena32(m.mapaEmision);
    out.f32s(m.uvEscala, 2);
    out.f32s(m.uvDesplazamiento, 2);
    if (m.dobleCara) out.u8(1u);
}

void leerMaterial(Lector& in, Material& m) {
    const bool v4 = siguenLos4(in, kMaterialV4);
    const bool v3 = v4 || siguenLos4(in, kMaterialV3);
    const bool v2 = !v3 && siguenLos4(in, kMaterialV2);
    const bool v1 = !v3 && !v2 && siguenLos4(in, kMaterialV1);
    if (v1 || v2 || v3) in.u32();
    in.f32s(m.ambiente, 4);
    in.f32s(m.difuso, 4);
    in.f32s(m.especular, 4);
    in.f32s(m.emision, 4);
    m.brillo = in.f32();
    m.mapaDifuso.clear();
    m.mapaEspecular.clear();
    m.mapaNormal.clear();
    m.mapaEmision.clear();
    m.uvEscala[0] = m.uvEscala[1] = 1.f;
    m.uvDesplazamiento[0] = m.uvDesplazamiento[1] = 0.f;
    m.dobleCara = false;
    if (v2 || v3) {
        m.mapaDifuso = leerRutaTextura(in);
        m.mapaEspecular = leerRutaTextura(in);
        m.mapaNormal = leerRutaTextura(in);
        m.mapaEmision = leerRutaTextura(in);
        if (v3) {
            in.f32s(m.uvEscala, 2);
            in.f32s(m.uvDesplazamiento, 2);
            if (m.uvEscala[0] == 0.f) m.uvEscala[0] = 1.f;
            if (m.uvEscala[1] == 0.f) m.uvEscala[1] = 1.f;
        }
        if (v4) m.dobleCara = (in.u8() & 1u) != 0;
    } else if (v1) {
        m.mapaDifuso = leerRutaTextura(in);
    }
}

// ---- SpriteRenderer ----

void escribirSprite(Escritor& out, const SpriteRenderer& s) {
    out.crudo(kSpriteV2, 4);
    out.f32s(s.tinte, 4);
    out.f32s(s.tamano, 2);
    out.f32s(s.uvRect, 4);
    out.cadena32(s.textura);
    out.u8(s.filtroCercano ? 1u : 0u);
}

void leerSprite(Lector& in, SpriteRenderer& s) {
    const bool v2 = siguenLos4(in, kSpriteV2);
    const bool v1 = !v2 && siguenLos4(in, kSpriteV1);
    if (v1 || v2) in.u32();
    in.f32s(s.tinte, 4);
    in.f32s(s.tamano, 2);
    in.f32s(s.uvRect, 4);
    s.textura.clear();
    s.filtroCercano = false;
    if (v1 || v2) s.textura = leerRutaTextura(in);
    if (v2 && in.ok() && !in.fin()) s.filtroCercano = (in.u8() & 1u) != 0;
}

// ---- CameraComponent ----

void escribirCamara(Escritor& out, const CameraComponent& c) {
    out.u32(kMarcaCamara);
    out.u32(kVersionCamara);
    out.f32(c.fov);
    out.f32(c.cerca);
    out.f32(c.lejos);
    out.f32(c.velocidad);
    out.booleano(c.vistaPrevia);
    out.i32(c.proyeccion);
    out.f32(c.tamanoOrto);
}

void leerCamara(Lector& in, CameraComponent& c) {
    std::uint32_t marca = 0;
    if (in.espiar32(marca) && marca == kMarcaCamara) {
        in.u32();
        in.u32();  // version: el motor no la usa para decidir el layout
        c.fov = in.f32();
        c.cerca = in.f32();
        c.lejos = in.f32();
        c.velocidad = in.f32();
        c.vistaPrevia = in.booleano();
        const std::int32_t p = in.i32();
        c.proyeccion = p == CameraComponent::Ortografica ? CameraComponent::Ortografica
                                                         : CameraComponent::Perspectiva;
        c.tamanoOrto = in.f32();
        return;
    }
    c.fov = in.f32();
    c.cerca = in.f32();
    c.lejos = in.f32();
    c.velocidad = in.f32();
    c.vistaPrevia = in.booleano();
    c.proyeccion = CameraComponent::Perspectiva;
    c.tamanoOrto = 5.f;
}

// ---- PropiedadesEscena ----

void escribirPropiedadesEscena(Escritor& out, const PropiedadesEscena& p) {
    out.u32(kMarcaPropiedadesEscena);
    out.u32(kVersionPropiedadesEscena);
    out.u32(kLargoPropiedadesEscenaV1);
    out.f32s(p.luzAmbiente, 3);
    out.booleano(p.nieblaActiva);
    out.f32s(p.nieblaColor, 3);
    out.f32(p.nieblaInicio);
    out.f32(p.nieblaFin);
    out.f32s(p.gravedad, 3);
    out.booleano(p.fondo2DPropio);
    out.f32s(p.fondo2D, 3);
}

void leerPropiedadesEscena(Lector& in, PropiedadesEscena& p) {
    if (in.u32() != kMarcaPropiedadesEscena) {
        in.fallar("marca de PropiedadesEscena invalida");
        return;
    }
    in.u32();  // version: los campos nuevos van al final, el largo alcanza
    const std::uint32_t largo = in.u32();
    if (!in.ok()) return;
    if (largo > in.restante()) {
        in.fallar("PropiedadesEscena mas largo que el archivo");
        return;
    }
    const std::size_t fin = in.posicion() + largo;
    if (largo >= kLargoPropiedadesEscenaV1) {
        in.f32s(p.luzAmbiente, 3);
        p.nieblaActiva = in.booleano();
        in.f32s(p.nieblaColor, 3);
        p.nieblaInicio = in.f32();
        p.nieblaFin = in.f32();
        in.f32s(p.gravedad, 3);
        p.fondo2DPropio = in.booleano();
        in.f32s(p.fondo2D, 3);
    }
    // Campos de una version mas nueva: se saltan.
    if (in.ok()) in.irA(fin);
}

// ---- Componentes del Canvas ----
//
// Cada bloque: marca, version y largo de los datos. El lector lee los campos
// que conoce y salta al final del bloque, asi una version mas nueva con campos
// agregados al final sigue cargando.

template <typename Escribir>
void escribirBloqueUI(Escritor& out, std::uint32_t marca, Escribir&& escribir) {
    Escritor cuerpo;
    escribir(cuerpo);
    out.u32(marca);
    out.u32(kVersionUI);
    out.u32(static_cast<std::uint32_t>(cuerpo.tamano()));
    out.crudo(cuerpo.datos());
}

// Lee la cabecera y deja `fin` en el final del bloque. False si es invalida.
bool abrirBloqueUI(Lector& in, std::uint32_t marca, const char* nombre, std::size_t& fin) {
    if (in.u32() != marca) {
        in.fallar(std::string("marca de ") + nombre + " invalida");
        return false;
    }
    in.u32();  // version: los campos nuevos van al final, el largo alcanza
    const std::uint32_t largo = in.u32();
    if (!in.ok()) return false;
    if (largo > in.restante()) {
        in.fallar(std::string(nombre) + " mas largo que el archivo");
        return false;
    }
    fin = in.posicion() + largo;
    return true;
}

// Cierra el bloque: un campo que se paso del largo es un bloque danado.
void cerrarBloqueUI(Lector& in, std::size_t fin, const char* nombre) {
    if (!in.ok()) return;
    if (in.posicion() > fin) {
        in.fallar(std::string(nombre) + " mas corto que sus campos");
        return;
    }
    in.irA(fin);
}

void escribirCanvas(Escritor& out, const Canvas& c) {
    escribirBloqueUI(out, kMarcaCanvas, [&c](Escritor& e) {
        e.u8(c.modo);
        e.i32(c.orden);
        e.u8(c.modoEscalado);
        e.f32s(c.referencia, 2);
        e.f32(c.mezcla);
        e.f32(c.factorFijo);
        e.cadena32(c.camara);
        e.f32(c.distancia);
        e.f32(c.pixelesPorUnidad);
    });
}

void leerCanvas(Lector& in, Canvas& c) {
    std::size_t fin = 0;
    if (!abrirBloqueUI(in, kMarcaCanvas, "Canvas", fin)) return;
    c.modo = in.u8();
    c.orden = in.i32();
    c.modoEscalado = in.u8();
    in.f32s(c.referencia, 2);
    c.mezcla = in.f32();
    c.factorFijo = in.f32();
    // Campos de Camara y Mundo: un Canvas guardado antes no los trae y se
    // queda con los valores por defecto.
    if (in.posicion() < fin) {
        c.camara = in.cadena32(limites::kTexto);
        c.distancia = in.f32();
        c.pixelesPorUnidad = in.f32();
    }
    cerrarBloqueUI(in, fin, "Canvas");
}

void escribirRectTransformUI(Escritor& out, const RectTransformUI& r) {
    escribirBloqueUI(out, kMarcaRectTransformUI, [&r](Escritor& e) {
        e.f32s(r.anclaMin, 2);
        e.f32s(r.anclaMax, 2);
        e.f32s(r.pivote, 2);
        e.f32s(r.posicion, 2);
        e.f32s(r.tamano, 2);
    });
}

void leerRectTransformUI(Lector& in, RectTransformUI& r) {
    std::size_t fin = 0;
    if (!abrirBloqueUI(in, kMarcaRectTransformUI, "RectTransformUI", fin)) return;
    in.f32s(r.anclaMin, 2);
    in.f32s(r.anclaMax, 2);
    in.f32s(r.pivote, 2);
    in.f32s(r.posicion, 2);
    in.f32s(r.tamano, 2);
    cerrarBloqueUI(in, fin, "RectTransformUI");
}

void escribirImagenUI(Escritor& out, const ImagenUI& i) {
    escribirBloqueUI(out, kMarcaImagenUI, [&i](Escritor& e) {
        e.f32s(i.color, 4);
        e.cadena32(i.rutaTextura);
        e.booleano(i.bloqueaRaton);
    });
}

void leerImagenUI(Lector& in, ImagenUI& i) {
    std::size_t fin = 0;
    if (!abrirBloqueUI(in, kMarcaImagenUI, "ImagenUI", fin)) return;
    in.f32s(i.color, 4);
    i.rutaTextura = in.cadena32(limites::kRuta);
    i.bloqueaRaton = in.booleano();
    cerrarBloqueUI(in, fin, "ImagenUI");
}

void escribirPanelUI(Escritor& out, const PanelUI& p) {
    escribirBloqueUI(out, kMarcaPanelUI, [&p](Escritor& e) {
        e.f32s(p.color, 4);
        e.booleano(p.bloqueaRaton);
    });
}

void leerPanelUI(Lector& in, PanelUI& p) {
    std::size_t fin = 0;
    if (!abrirBloqueUI(in, kMarcaPanelUI, "PanelUI", fin)) return;
    in.f32s(p.color, 4);
    p.bloqueaRaton = in.booleano();
    cerrarBloqueUI(in, fin, "PanelUI");
}

void escribirTextoUI(Escritor& out, const TextoUI& t) {
    escribirBloqueUI(out, kMarcaTextoUI, [&t](Escritor& e) {
        e.cadena32(t.texto);
        e.f32(t.tamanoFuente);
        e.f32s(t.color, 4);
        e.u8(t.alineacion);
        e.booleano(t.ajustarLinea);
    });
}

void leerTextoUI(Lector& in, TextoUI& t) {
    std::size_t fin = 0;
    if (!abrirBloqueUI(in, kMarcaTextoUI, "TextoUI", fin)) return;
    t.texto = in.cadena32(limites::kTexto);
    t.tamanoFuente = in.f32();
    in.f32s(t.color, 4);
    t.alineacion = in.u8();
    t.ajustarLinea = in.booleano();
    cerrarBloqueUI(in, fin, "TextoUI");
}

void escribirBotonUI(Escritor& out, const BotonUI& b) {
    escribirBloqueUI(out, kMarcaBotonUI, [&b](Escritor& e) {
        e.booleano(b.interactivo);
        e.f32s(b.colorNormal, 4);
        e.f32s(b.colorSobre, 4);
        e.f32s(b.colorPulsado, 4);
    });
}

void leerBotonUI(Lector& in, BotonUI& b) {
    std::size_t fin = 0;
    if (!abrirBloqueUI(in, kMarcaBotonUI, "BotonUI", fin)) return;
    b.interactivo = in.booleano();
    in.f32s(b.colorNormal, 4);
    in.f32s(b.colorSobre, 4);
    in.f32s(b.colorPulsado, 4);
    cerrarBloqueUI(in, fin, "BotonUI");
}

// ---- Efecto de pantalla ----

void escribirEfectoPantalla(Escritor& out, const EfectoPantalla& f) {
    escribirBloqueUI(out, kMarcaEfectoPantalla, [&f](Escritor& e) {
        e.cadena32(f.shader);
        e.u8(f.modo);
        e.cadena32(f.camara);
        e.u8(f.forma);
        e.f32s(f.tamano, 3);
        e.f32(f.distanciaMezcla);
        e.i32(f.prioridad);
        e.i32(f.orden);
        e.f32(f.intensidad);
        e.f32(f.fundidoEntrada);
        e.f32(f.fundidoSalida);
        e.booleano(f.previsualizarEnEditor);
        e.u32(static_cast<std::uint32_t>(f.parametros.size()));
        for (const ParametroEfecto& p : f.parametros) {
            e.cadena32(p.nombre);
            e.u8(p.tipo);
            e.f32s(p.valor, 4);
            e.cadena32(p.ruta);
        }
    });
}

void leerEfectoPantalla(Lector& in, EfectoPantalla& f) {
    std::size_t fin = 0;
    if (!abrirBloqueUI(in, kMarcaEfectoPantalla, "EfectoPantalla", fin)) return;
    f.shader = in.cadena32(limites::kRuta);
    f.modo = in.u8();
    f.camara = in.cadena32(limites::kNombre);
    f.forma = in.u8();
    in.f32s(f.tamano, 3);
    f.distanciaMezcla = in.f32();
    f.prioridad = in.i32();
    f.orden = in.i32();
    f.intensidad = in.f32();
    f.fundidoEntrada = in.f32();
    f.fundidoSalida = in.f32();
    f.previsualizarEnEditor = in.booleano();
    const std::uint32_t cantidad = in.u32();
    if (!in.ok()) return;
    if (cantidad > kMaxParametrosEfecto) {
        in.fallar("EfectoPantalla con demasiados parametros");
        return;
    }
    f.parametros.clear();
    f.parametros.reserve(cantidad);
    for (std::uint32_t i = 0; i < cantidad && in.ok(); ++i) {
        ParametroEfecto p;
        p.nombre = in.cadena32(limites::kNombre);
        p.tipo = in.u8();
        in.f32s(p.valor, 4);
        p.ruta = in.cadena32(limites::kRuta);
        f.parametros.push_back(std::move(p));
    }
    cerrarBloqueUI(in, fin, "EfectoPantalla");
}

// ---- Light ----

void escribirLuz(Escritor& out, const Light& l) {
    out.i32(l.tipo);
    out.f32s(l.ambiente, 3);
    out.f32s(l.difusa, 3);
    out.f32s(l.especular, 3);
    out.f32(l.constante);
    out.f32(l.lineal);
    out.f32(l.cuadratica);
    out.f32(l.anguloCono);
}

void leerLuz(Lector& in, Light& l) {
    l.tipo = in.i32();
    in.f32s(l.ambiente, 3);
    in.f32s(l.difusa, 3);
    in.f32s(l.especular, 3);
    l.constante = in.f32();
    l.lineal = in.f32();
    l.cuadratica = in.f32();
    l.anguloCono = in.f32();
}

// ---- AudioSource ----

void escribirAudio(Escritor& out, const AudioSource& a) {
    out.cadena64(a.clip);
    out.f32(a.volumen);
    out.booleano(a.repetir);
    out.booleano(a.autoReproducir);
    out.booleano(a.espacial);
}

void leerAudio(Lector& in, AudioSource& a) {
    a.clip = in.cadena64(limites::kRuta);
    a.volumen = in.f32();
    a.repetir = in.booleano();
    a.autoReproducir = in.booleano();
    // `espacial` se agrego despues: el motor lo lee si queda un byte.
    a.espacial = (in.ok() && !in.fin()) ? in.booleano() : false;
}

// ---- RigidBody ----

bool rigidBodyUsaV4(const RigidBody& r) {
    return r.capa != 0 || r.ccd != 0 || !r.puedeDormir;
}

void escribirRigidBody(Escritor& out, const RigidBody& r) {
    const bool v4 = rigidBodyUsaV4(r);
    out.u32(kMarcaRigidBody);
    out.u32(v4 ? kVersionRigidBody : kVersionRigidBodySinCapas);
    out.booleano(r.activo);
    out.f32(r.masa);
    out.f32s(r.posicion, 3);
    out.f32s(r.rotacion, 4);
    out.booleano(r.usarGravedad);
    out.f32(r.escalaGravedad);
    out.f32(r.friccion);
    for (bool b : r.congelarPosicion) out.booleano(b);
    for (bool b : r.congelarRotacion) out.booleano(b);
    out.booleano(r.sensor);
    if (v4) {
        out.u8(r.capa);
        out.u8(r.ccd);
        out.booleano(r.puedeDormir);
    }
}

void leerRigidBody(Lector& in, RigidBody& r) {
    const RigidBody porDefecto;
    std::uint32_t marca = 0;
    if (in.espiar32(marca) && marca == kMarcaRigidBody) {
        in.u32();
        const std::uint32_t version = in.u32();
        r.activo = in.booleano();
        if (version < 1 || version > kVersionRigidBody) {
            in.fallar("version de RigidBody desconocida (" + std::to_string(version) + ")");
            return;
        }
        r.masa = in.f32();
        in.f32s(r.posicion, 3);
        in.f32s(r.rotacion, 4);
        if (version == 1) {
            r.usarGravedad = porDefecto.usarGravedad;
            r.escalaGravedad = porDefecto.escalaGravedad;
            r.friccion = porDefecto.friccion;
            for (bool& b : r.congelarPosicion) b = false;
            for (bool& b : r.congelarRotacion) b = false;
            r.sensor = false;
            return;
        }
        r.usarGravedad = in.booleano();
        r.escalaGravedad = in.f32();
        r.friccion = in.f32();
        for (bool& b : r.congelarPosicion) b = in.booleano();
        for (bool& b : r.congelarRotacion) b = in.booleano();
        r.sensor = version >= 3 ? in.booleano() : false;
        if (version >= 4) {
            r.capa = in.u8();
            r.ccd = in.u8();
            r.puedeDormir = in.booleano();
            if (r.capa > 31 || r.ccd > 2) in.fallar("RigidBody v4 con capa o ccd fuera de rango");
        } else {
            r.capa = porDefecto.capa;
            r.ccd = porDefecto.ccd;
            r.puedeDormir = porDefecto.puedeDormir;
        }
        return;
    }
    r.activo = true;
    r.masa = in.f32();
    in.f32s(r.posicion, 3);
    in.f32s(r.rotacion, 4);
    r.usarGravedad = porDefecto.usarGravedad;
    r.escalaGravedad = porDefecto.escalaGravedad;
    r.friccion = porDefecto.friccion;
    for (bool& b : r.congelarPosicion) b = false;
    for (bool& b : r.congelarRotacion) b = false;
    r.sensor = false;
}

// ---- Colliders ----

void escribirCollider(Escritor& out, const Collider& c) {
    out.u32(kMarcaCollider);
    out.u32(kVersionCollider);
    out.booleano(c.visible);
    out.f32(c.radio);
    escribirTransformImpl(out, c.transformPadre);
    escribirTransformImpl(out, c.desplazamiento);
}

void leerCollider(Lector& in, Collider& c) {
    std::uint32_t marca = 0;
    if (in.espiar32(marca) && marca == kMarcaCollider) {
        in.u32();
        const std::uint32_t version = in.u32();
        c.visible = in.booleano();
        if (version != kVersionCollider) {
            in.fallar("version de Collider desconocida (" + std::to_string(version) + ")");
            return;
        }
    } else {
        c.visible = false;
    }
    c.radio = in.f32();
    c.transformPadre = leerTransformImpl(in);
    c.desplazamiento = leerTransformImpl(in);
}

void escribirCubo(Escritor& out, const CubeCollider& c) {
    out.crudo(kCuboV2, 4);
    escribirCollider(out, c.base);
    out.f32s(c.semiEjes, 3);
}

void leerCubo(Lector& in, CubeCollider& c) {
    const bool v2 = siguenLos4(in, kCuboV2);
    if (v2) in.u32();
    leerCollider(in, c.base);
    if (v2) {
        in.f32s(c.semiEjes, 3);
    } else {
        c.semiEjes[0] = c.semiEjes[1] = c.semiEjes[2] = c.base.radio;
    }
}

// ---- Script ----

void escribirValor(Escritor& out, const ValorCampo& v);

void escribirListaValores(Escritor& out, const std::vector<ValorCampo>& lista) {
    out.u32(static_cast<std::uint32_t>(lista.size()));
    for (const ValorCampo& e : lista) {
        out.cadena32(e.nombre);
        out.u8(static_cast<std::uint8_t>(e.tag));
        escribirValor(out, e);
    }
}

void escribirValor(Escritor& out, const ValorCampo& v) {
    switch (v.tag) {
        case TagCampo::Entero: out.i32(v.entero); break;
        case TagCampo::Flotante: out.f32(v.flotante); break;
        case TagCampo::Doble: out.f64(v.doble); break;
        case TagCampo::Booleano: out.u8(v.booleano ? 1u : 0u); break;
        case TagCampo::Texto:
        case TagCampo::Objeto:
        case TagCampo::Componente: out.cadena32(v.texto); break;
        case TagCampo::Vec3: out.f32s(v.vec3.data(), 3); break;
        case TagCampo::Enteros:
            out.u32(static_cast<std::uint32_t>(v.enteros.size()));
            for (std::int32_t e : v.enteros) out.i32(e);
            break;
        case TagCampo::Flotantes:
            out.u32(static_cast<std::uint32_t>(v.flotantes.size()));
            for (float e : v.flotantes) out.f32(e);
            break;
        case TagCampo::Dobles:
            out.u32(static_cast<std::uint32_t>(v.dobles.size()));
            for (double e : v.dobles) out.f64(e);
            break;
        case TagCampo::Booleanos:
            out.u32(static_cast<std::uint32_t>(v.booleanos.size()));
            for (bool e : v.booleanos) out.u8(e ? 1u : 0u);
            break;
        case TagCampo::Textos:
        case TagCampo::Objetos:
            out.u32(static_cast<std::uint32_t>(v.textos.size()));
            for (const std::string& e : v.textos) out.cadena32(e);
            break;
        case TagCampo::Vec3s:
            out.u32(static_cast<std::uint32_t>(v.vec3s.size()));
            for (const Vec3& e : v.vec3s) out.f32s(e.data(), 3);
            break;
        case TagCampo::Grupo: escribirListaValores(out, v.grupo); break;
        case TagCampo::Grupos:
            out.u32(static_cast<std::uint32_t>(v.grupos.size()));
            for (const auto& g : v.grupos) escribirListaValores(out, g);
            break;
    }
}

TagCampo leerTag(Lector& in) {
    const std::uint8_t byte = in.u8();
    if (byte > kUltimoTagCampo) {
        in.fallar("tipo de campo de script desconocido (" + std::to_string(byte) + ")");
        return TagCampo::Entero;
    }
    return static_cast<TagCampo>(byte);
}

std::uint32_t leerCantidad(Lector& in, std::size_t bytesPorElemento) {
    const std::uint32_t n = in.u32();
    if (!in.ok()) return 0;
    if (n > limites::kCantidad || static_cast<std::size_t>(n) * bytesPorElemento > in.restante()) {
        in.fallar("cantidad invalida en un campo de script (" + std::to_string(n) + ")");
        return 0;
    }
    return n;
}

void leerValor(Lector& in, ValorCampo& v, unsigned profundidad);

std::vector<ValorCampo> leerListaValores(Lector& in, unsigned profundidad) {
    std::vector<ValorCampo> lista;
    const std::uint32_t n = leerCantidad(in, sizeof(std::uint32_t));
    lista.reserve(n);
    for (std::uint32_t i = 0; i < n && in.ok(); ++i) {
        ValorCampo e;
        e.nombre = in.cadena32(limites::kTexto);
        e.tag = leerTag(in);
        leerValor(in, e, profundidad + 1);
        lista.push_back(std::move(e));
    }
    return in.ok() ? lista : std::vector<ValorCampo>{};
}

void leerValor(Lector& in, ValorCampo& v, unsigned profundidad) {
    if (profundidad > limites::kProfundidad) {
        in.fallar("campos de script anidados demasiado profundo");
        return;
    }
    switch (v.tag) {
        case TagCampo::Entero: v.entero = in.i32(); break;
        case TagCampo::Flotante: v.flotante = in.f32(); break;
        case TagCampo::Doble: v.doble = in.f64(); break;
        case TagCampo::Booleano: v.booleano = in.u8() != 0; break;
        case TagCampo::Texto:
        case TagCampo::Objeto:
        case TagCampo::Componente: v.texto = in.cadena32(limites::kTexto); break;
        case TagCampo::Vec3: in.f32s(v.vec3.data(), 3); break;
        case TagCampo::Enteros: {
            const std::uint32_t n = leerCantidad(in, 4);
            v.enteros.resize(n);
            for (auto& e : v.enteros) e = in.i32();
            break;
        }
        case TagCampo::Flotantes: {
            const std::uint32_t n = leerCantidad(in, 4);
            v.flotantes.resize(n);
            for (auto& e : v.flotantes) e = in.f32();
            break;
        }
        case TagCampo::Dobles: {
            const std::uint32_t n = leerCantidad(in, 8);
            v.dobles.resize(n);
            for (auto& e : v.dobles) e = in.f64();
            break;
        }
        case TagCampo::Booleanos: {
            const std::uint32_t n = leerCantidad(in, 1);
            v.booleanos.resize(n);
            for (std::uint32_t i = 0; i < n; ++i) v.booleanos[i] = in.u8() != 0;
            break;
        }
        case TagCampo::Textos:
        case TagCampo::Objetos: {
            const std::uint32_t n = leerCantidad(in, 4);
            v.textos.resize(n);
            for (auto& e : v.textos) e = in.cadena32(limites::kTexto);
            break;
        }
        case TagCampo::Vec3s: {
            const std::uint32_t n = leerCantidad(in, 12);
            v.vec3s.resize(n);
            for (auto& e : v.vec3s) in.f32s(e.data(), 3);
            break;
        }
        case TagCampo::Grupo: v.grupo = leerListaValores(in, profundidad); break;
        case TagCampo::Grupos: {
            const std::uint32_t n = leerCantidad(in, 4);
            v.grupos.reserve(n);
            for (std::uint32_t g = 0; g < n && in.ok(); ++g)
                v.grupos.push_back(leerListaValores(in, profundidad));
            break;
        }
    }
}

void escribirMetadatos(Escritor& out, const std::vector<DefCampo>& campos) {
    out.u64(campos.size());
    for (const DefCampo& c : campos) {
        out.cadena64(c.nombre);
        out.u8(static_cast<std::uint8_t>(c.tag));
        escribirMetadatos(out, c.subcampos);
    }
}

std::vector<DefCampo> leerMetadatos(Lector& in, unsigned profundidad) {
    std::vector<DefCampo> campos;
    if (profundidad > limites::kProfundidad) {
        in.fallar("metadatos de script anidados demasiado profundo");
        return campos;
    }
    const std::uint64_t n = in.u64();
    if (!in.ok()) return campos;
    if (n > limites::kCantidad || n * 8 > in.restante()) {
        in.fallar("cantidad invalida en los metadatos de script (" + std::to_string(n) + ")");
        return campos;
    }
    campos.reserve(static_cast<std::size_t>(n));
    for (std::uint64_t i = 0; i < n && in.ok(); ++i) {
        DefCampo c;
        c.nombre = in.cadena64(limites::kNombre);
        c.tag = leerTag(in);
        c.subcampos = leerMetadatos(in, profundidad + 1);
        campos.push_back(std::move(c));
    }
    return in.ok() ? campos : std::vector<DefCampo>{};
}

void escribirScript(Escritor& out, const Script& s) {
    out.u32(kMarcaScript);
    out.u32(kVersionScript);
    out.cadena64(s.ruta);
    out.cadena64(s.clase);
    escribirListaValores(out, s.valores);
    out.cadena64(s.nombreComponente);
    if (s.metadatos.empty())
        escribirMetadatos(out, metadatosDesdeValores(s.valores));
    else
        escribirMetadatos(out, s.metadatos);
}

void leerScript(Lector& in, Script& s) {
    std::uint32_t marca = 0;
    if (in.espiar32(marca) && marca == kMarcaScript) {
        in.u32();
        const std::uint32_t version = in.u32();
        s.ruta = in.cadena64(limites::kRuta);
        s.clase = in.cadena64(limites::kNombre);
        s.valores.clear();
        if (version >= 1) s.valores = leerListaValores(in, 0);
        s.nombreComponente.clear();
        if (version >= 2) s.nombreComponente = in.cadena64(limites::kNombre);
        s.metadatos.clear();
        if (version >= 3) s.metadatos = leerMetadatos(in, 0);
        return;
    }
    s.ruta = in.cadena64(limites::kRuta);
    s.clase = in.cadena64(limites::kNombre);
    s.valores.clear();
    s.nombreComponente.clear();
    s.metadatos.clear();
}

template <class>
constexpr bool kSiempreFalso = false;

}  // namespace

std::vector<DefCampo> metadatosDesdeValores(const std::vector<ValorCampo>& valores) {
    std::vector<DefCampo> campos;
    campos.reserve(valores.size());
    for (const ValorCampo& v : valores) {
        DefCampo c;
        c.nombre = v.nombre;
        c.tag = v.tag;
        if (v.tag == TagCampo::Grupo) {
            c.subcampos = metadatosDesdeValores(v.grupo);
        } else if (v.tag == TagCampo::Grupos && !v.grupos.empty()) {
            c.subcampos = metadatosDesdeValores(v.grupos.front());
        }
        campos.push_back(std::move(c));
    }
    return campos;
}

const char* nombreTagCampo(TagCampo tag) {
    switch (tag) {
        case TagCampo::Entero: return "Entero";
        case TagCampo::Flotante: return "Flotante";
        case TagCampo::Doble: return "Doble";
        case TagCampo::Booleano: return "Booleano";
        case TagCampo::Texto: return "Texto";
        case TagCampo::Vec3: return "Vec3";
        case TagCampo::Enteros: return "Enteros";
        case TagCampo::Flotantes: return "Flotantes";
        case TagCampo::Dobles: return "Dobles";
        case TagCampo::Booleanos: return "Booleanos";
        case TagCampo::Textos: return "Textos";
        case TagCampo::Vec3s: return "Vec3s";
        case TagCampo::Grupo: return "Grupo";
        case TagCampo::Grupos: return "Grupos";
        case TagCampo::Objeto: return "Objeto";
        case TagCampo::Objetos: return "Objetos";
        case TagCampo::Componente: return "Componente";
    }
    return "Desconocido";
}

bool tagCampoDesdeNombre(const std::string& nombre, TagCampo& tag) {
    for (std::uint8_t i = 0; i <= kUltimoTagCampo; ++i) {
        if (nombre == nombreTagCampo(static_cast<TagCampo>(i))) {
            tag = static_cast<TagCampo>(i);
            return true;
        }
    }
    return false;
}

std::string nombreSimpleTipo(const std::string& nombre) {
    std::string base = nombre;
    for (const char* prefijo : {"class ", "struct ", "union ", "enum "}) {
        const std::size_t largo = std::strlen(prefijo);
        if (base.compare(0, largo, prefijo) == 0) {
            base.erase(0, largo);
            break;
        }
    }
    const std::size_t separador = base.rfind("::");
    if (separador != std::string::npos) base = base.substr(separador + 2);
    if (base == "Camera") base = "CameraComponent";  // alias del catalogo del motor
    return base;
}

std::string Componente::tipo() const { return nombreSimpleTipo(nombreTipo); }

const char* nombreTipoDe(const DatosComponente& datos) {
    return std::visit(
        [](const auto& d) -> const char* {
            using T = std::decay_t<decltype(d)>;
            if constexpr (std::is_same_v<T, Transform>) return "Transform";
            else if constexpr (std::is_same_v<T, Color>) return "Color";
            else if constexpr (std::is_same_v<T, Model>) return "Model";
            else if constexpr (std::is_same_v<T, Material>) return "Material";
            else if constexpr (std::is_same_v<T, SpriteRenderer>) return "SpriteRenderer";
            else if constexpr (std::is_same_v<T, CameraComponent>) return "CameraComponent";
            else if constexpr (std::is_same_v<T, Light>) return "Light";
            else if constexpr (std::is_same_v<T, AudioSource>) return "AudioSource";
            else if constexpr (std::is_same_v<T, RigidBody>) return "RigidBody";
            else if constexpr (std::is_same_v<T, CubeCollider>) return "CubeCollider";
            else if constexpr (std::is_same_v<T, EsfereCollider>) return "EsfereCollider";
            else if constexpr (std::is_same_v<T, Script>) return "Script";
            else if constexpr (std::is_same_v<T, PropiedadesEscena>) return "PropiedadesEscena";
            else if constexpr (std::is_same_v<T, Canvas>) return "Canvas";
            else if constexpr (std::is_same_v<T, RectTransformUI>) return "RectTransformUI";
            else if constexpr (std::is_same_v<T, ImagenUI>) return "ImagenUI";
            else if constexpr (std::is_same_v<T, PanelUI>) return "PanelUI";
            else if constexpr (std::is_same_v<T, TextoUI>) return "TextoUI";
            else if constexpr (std::is_same_v<T, BotonUI>) return "BotonUI";
            else if constexpr (std::is_same_v<T, EfectoPantalla>) return "EfectoPantalla";
            else static_assert(kSiempreFalso<T>, "componente sin nombre");
        },
        datos);
}

bool componentePorDefecto(const std::string& tipo, DatosComponente& salida) {
    const std::string simple = nombreSimpleTipo(tipo);
    if (simple == "Transform") salida = Transform{};
    else if (simple == "Color") salida = Color{};
    else if (simple == "Model") salida = Model{};
    else if (simple == "Material") salida = Material{};
    else if (simple == "SpriteRenderer") salida = SpriteRenderer{};
    else if (simple == "CameraComponent") salida = CameraComponent{};
    else if (simple == "Light") salida = Light{};
    else if (simple == "AudioSource") salida = AudioSource{};
    else if (simple == "RigidBody") salida = RigidBody{};
    else if (simple == "CubeCollider") salida = CubeCollider{};
    else if (simple == "EsfereCollider") salida = EsfereCollider{};
    else if (simple == "Script") salida = Script{};
    else if (simple == "PropiedadesEscena") salida = PropiedadesEscena{};
    else if (simple == "Canvas") salida = Canvas{};
    else if (simple == "RectTransformUI") salida = RectTransformUI{};
    else if (simple == "ImagenUI") salida = ImagenUI{};
    else if (simple == "PanelUI") salida = PanelUI{};
    else if (simple == "TextoUI") salida = TextoUI{};
    else if (simple == "BotonUI") salida = BotonUI{};
    else if (simple == "EfectoPantalla") salida = EfectoPantalla{};
    else return false;
    return true;
}

const std::vector<std::string>& tiposSoportados() {
    static const std::vector<std::string> tipos = {
        "Transform", "Color",  "Model",     "Material",     "SpriteRenderer", "CameraComponent",
        "Light",     "AudioSource", "RigidBody", "CubeCollider", "EsfereCollider", "Script",
        "PropiedadesEscena", "Canvas", "RectTransformUI", "ImagenUI", "PanelUI", "TextoUI",
        "BotonUI", "EfectoPantalla"};
    return tipos;
}

const std::vector<std::string>& tiposDelMotor() {
    static const std::vector<std::string> tipos = {
        "Transform",       "Color",           "CameraComponent",    "Material",
        "Materiales",      "Light",           "Model",              "Grid",
        "Skybox",          "Terreno",         "Sombras",            "SpriteRenderer",
        "Animador2D",      "Tilemap",         "EsfereCollider",     "CubeCollider",
        "MallaCollider",   "CapsuleCollider", "TilemapCollider",    "TerrenoCollider",
        "RigidBody",
        "Script",          "AudioSource",     "Musica",             "EmisorParticulas",
        "AnimadorTransform", "AnimadorEsqueletico", "InterfaceComponent", "InterfazGrafica",
        "PropiedadesEscena", "Canvas",              "RectTransformUI",    "ImagenUI",
        "PanelUI",           "TextoUI",             "BotonUI",            "EfectoPantalla"};
    return tipos;
}

void escribirTransform(Escritor& out, const Transform& t) { escribirTransformImpl(out, t); }
Transform leerTransform(Lector& in) { return leerTransformImpl(in); }

void escribirDatos(Escritor& out, const DatosComponente& datos) {
    std::visit(
        [&out](const auto& d) {
            using T = std::decay_t<decltype(d)>;
            if constexpr (std::is_same_v<T, Transform>) escribirTransformImpl(out, d);
            else if constexpr (std::is_same_v<T, Color>) out.f32s(d.rgb, 3);
            else if constexpr (std::is_same_v<T, Model>) out.cadena64(d.ruta);
            else if constexpr (std::is_same_v<T, Material>) escribirMaterial(out, d);
            else if constexpr (std::is_same_v<T, SpriteRenderer>) escribirSprite(out, d);
            else if constexpr (std::is_same_v<T, CameraComponent>) escribirCamara(out, d);
            else if constexpr (std::is_same_v<T, Light>) escribirLuz(out, d);
            else if constexpr (std::is_same_v<T, AudioSource>) escribirAudio(out, d);
            else if constexpr (std::is_same_v<T, RigidBody>) escribirRigidBody(out, d);
            else if constexpr (std::is_same_v<T, CubeCollider>) escribirCubo(out, d);
            else if constexpr (std::is_same_v<T, EsfereCollider>) escribirCollider(out, d.base);
            else if constexpr (std::is_same_v<T, Script>) escribirScript(out, d);
            else if constexpr (std::is_same_v<T, PropiedadesEscena>) escribirPropiedadesEscena(out, d);
            else if constexpr (std::is_same_v<T, Canvas>) escribirCanvas(out, d);
            else if constexpr (std::is_same_v<T, RectTransformUI>) escribirRectTransformUI(out, d);
            else if constexpr (std::is_same_v<T, ImagenUI>) escribirImagenUI(out, d);
            else if constexpr (std::is_same_v<T, PanelUI>) escribirPanelUI(out, d);
            else if constexpr (std::is_same_v<T, TextoUI>) escribirTextoUI(out, d);
            else if constexpr (std::is_same_v<T, BotonUI>) escribirBotonUI(out, d);
            else if constexpr (std::is_same_v<T, EfectoPantalla>) escribirEfectoPantalla(out, d);
            else static_assert(kSiempreFalso<T>, "componente sin escritor");
        },
        datos);
}

void leerDatos(Lector& in, DatosComponente& datos) {
    std::visit(
        [&in](auto& d) {
            using T = std::decay_t<decltype(d)>;
            if constexpr (std::is_same_v<T, Transform>) d = leerTransformImpl(in);
            else if constexpr (std::is_same_v<T, Color>) in.f32s(d.rgb, 3);
            else if constexpr (std::is_same_v<T, Model>) d.ruta = in.cadena64(limites::kTexto);
            else if constexpr (std::is_same_v<T, Material>) leerMaterial(in, d);
            else if constexpr (std::is_same_v<T, SpriteRenderer>) leerSprite(in, d);
            else if constexpr (std::is_same_v<T, CameraComponent>) leerCamara(in, d);
            else if constexpr (std::is_same_v<T, Light>) leerLuz(in, d);
            else if constexpr (std::is_same_v<T, AudioSource>) leerAudio(in, d);
            else if constexpr (std::is_same_v<T, RigidBody>) leerRigidBody(in, d);
            else if constexpr (std::is_same_v<T, CubeCollider>) leerCubo(in, d);
            else if constexpr (std::is_same_v<T, EsfereCollider>) leerCollider(in, d.base);
            else if constexpr (std::is_same_v<T, Script>) leerScript(in, d);
            else if constexpr (std::is_same_v<T, PropiedadesEscena>) leerPropiedadesEscena(in, d);
            else if constexpr (std::is_same_v<T, Canvas>) leerCanvas(in, d);
            else if constexpr (std::is_same_v<T, RectTransformUI>) leerRectTransformUI(in, d);
            else if constexpr (std::is_same_v<T, ImagenUI>) leerImagenUI(in, d);
            else if constexpr (std::is_same_v<T, PanelUI>) leerPanelUI(in, d);
            else if constexpr (std::is_same_v<T, TextoUI>) leerTextoUI(in, d);
            else if constexpr (std::is_same_v<T, BotonUI>) leerBotonUI(in, d);
            else if constexpr (std::is_same_v<T, EfectoPantalla>) leerEfectoPantalla(in, d);
            else static_assert(kSiempreFalso<T>, "componente sin lector");
        },
        datos);
}

}  // namespace funshi::escena
