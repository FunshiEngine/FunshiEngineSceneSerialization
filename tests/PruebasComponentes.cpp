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
#include <algorithm>
#include <cstring>

#include "Ayuda.h"
#include "Prueba.h"

using namespace funshi::escena;
using ayuda::bytesDe;
using ayuda::idaYVuelta;

namespace {

template <class T>
T leerComo(const Bytes& b, bool* ok = nullptr, bool* fin = nullptr) {
    DatosComponente d = T{};
    Lector in(b);
    leerDatos(in, d);
    if (ok) *ok = in.ok();
    if (fin) *fin = in.fin();
    return std::get<T>(d);
}

void transformViejo(Escritor& out, float px) {
    // Sin marca: pos[3], escala[3], rot[4].
    const float pos[3] = {px, 2, 3}, esc[3] = {1, 1, 1}, rot[4] = {90, 0, 1, 0};
    out.f32s(pos, 3);
    out.f32s(esc, 3);
    out.f32s(rot, 4);
}

}  // namespace

PRUEBA(componentes_ida_y_vuelta_por_defecto) {
    for (const std::string& tipo : tiposSoportados()) {
        DatosComponente d;
        VERIFICAR(componentePorDefecto(tipo, d));
        if (!idaYVuelta(d)) prueba::fallar(__FILE__, __LINE__, "ida y vuelta: " + tipo);
    }
}

PRUEBA(componentes_ida_y_vuelta_con_valores) {
    Transform t;
    t.posicion[0] = 1.5f;
    t.rotacion[0] = 45.f;
    t.rotacion[2] = 1.f;
    t.congelarHijos = true;
    VERIFICAR(idaYVuelta(t));

    Material m;
    m.mapaDifuso = "Texturas/pasto.png";
    m.mapaNormal = "Texturas/pasto_n.png";
    m.uvEscala[0] = 4.f;
    m.uvDesplazamiento[1] = 0.25f;
    VERIFICAR(idaYVuelta(m));
    m.dobleCara = true;
    VERIFICAR(idaYVuelta(m));

    SpriteRenderer s;
    s.textura = "Sprites/heroe.png";
    s.filtroCercano = true;
    VERIFICAR(idaYVuelta(s));

    CameraComponent c;
    c.proyeccion = CameraComponent::Ortografica;
    c.tamanoOrto = 12.f;
    c.vistaPrevia = true;
    VERIFICAR(idaYVuelta(c));

    Light l;
    l.tipo = Light::Foco;
    l.anguloCono = 30.f;
    VERIFICAR(idaYVuelta(l));

    AudioSource a;
    a.clip = "Sonidos/salto.wav";
    a.espacial = true;
    VERIFICAR(idaYVuelta(a));

    RigidBody r;
    r.masa = 3.f;
    r.congelarRotacion[1] = true;
    r.sensor = true;
    VERIFICAR(idaYVuelta(r));

    CubeCollider cubo;
    cubo.semiEjes[1] = 2.f;
    cubo.base.desplazamiento.posicion[1] = 0.5f;
    VERIFICAR(idaYVuelta(cubo));

    EsfereCollider esfera;
    esfera.base.radio = 2.f;
    VERIFICAR(idaYVuelta(esfera));

    VERIFICAR(idaYVuelta(Model{"Modelos/casa.obj"}));
    Color color;
    color.rgb[2] = 1.f;
    VERIFICAR(idaYVuelta(color));
}

PRUEBA(componentes_formato_transform) {
    Transform t;
    t.posicion[0] = 1.f;
    const Bytes b = bytesDe(t);
    // marca + 10 floats + 1 byte
    VERIFICAR_IGUAL(b.size(), 4u + 40u + 1u);
    VERIFICAR_IGUAL(int(b[0]), 0x32);  // "TRF2" little-endian: 0x54524632
    VERIFICAR_IGUAL(int(b[3]), 0x54);
}

PRUEBA(componentes_transform_viejo) {
    Escritor out;
    transformViejo(out, 7.f);
    bool ok = false, fin = false;
    const Transform t = leerComo<Transform>(out.tomar(), &ok, &fin);
    VERIFICAR(ok && fin);
    VERIFICAR_IGUAL(t.posicion[0], 7.f);
    VERIFICAR_IGUAL(t.rotacion[0], 90.f);
    VERIFICAR(!t.congelarHijos);
}

PRUEBA(componentes_material_versiones) {
    const float ambiente[4] = {0.1f, 0.2f, 0.3f, 1}, color[4] = {1, 1, 1, 1};
    auto base = [&](Escritor& out) {
        out.f32s(ambiente, 4);
        out.f32s(color, 4);
        out.f32s(color, 4);
        out.f32s(color, 4);
        out.f32(16.f);
    };
    {  // sin marca: solo colores y brillo
        Escritor out;
        base(out);
        bool ok = false, fin = false;
        const Material m = leerComo<Material>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR_IGUAL(m.brillo, 16.f);
        VERIFICAR(m.mapaDifuso.empty());
    }
    {  // FMtA: una textura
        Escritor out;
        out.crudo("FMtA", 4);
        base(out);
        out.cadena32("a.png");
        bool ok = false, fin = false;
        const Material m = leerComo<Material>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR_IGUAL(m.mapaDifuso, std::string("a.png"));
    }
    {  // FMtB: cuatro texturas, sin UV
        Escritor out;
        out.crudo("FMtB", 4);
        base(out);
        for (const char* r : {"d.png", "s.png", "n.png", "e.png"}) out.cadena32(r);
        bool ok = false, fin = false;
        const Material m = leerComo<Material>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR_IGUAL(m.mapaEmision, std::string("e.png"));
        VERIFICAR_IGUAL(m.uvEscala[0], 1.f);
    }
    {  // FMtC con escala UV 0: se lee como 1
        Escritor out;
        out.crudo("FMtC", 4);
        base(out);
        for (int i = 0; i < 4; ++i) out.cadena32("");
        const float uv[4] = {0, 3, 0.5f, 0};
        out.f32s(uv, 4);
        bool ok = false, fin = false;
        const Material m = leerComo<Material>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR_IGUAL(m.uvEscala[0], 1.f);
        VERIFICAR_IGUAL(m.uvEscala[1], 3.f);
        VERIFICAR_IGUAL(m.uvDesplazamiento[0], 0.5f);
        VERIFICAR(!m.dobleCara);
    }
    {  // FMtD: v3 + banderas (bit 0 = doble cara)
        Escritor out;
        out.crudo("FMtD", 4);
        base(out);
        for (int i = 0; i < 4; ++i) out.cadena32("");
        const float uv[4] = {1, 1, 0, 0};
        out.f32s(uv, 4);
        out.u8(1u);
        bool ok = false, fin = false;
        const Material m = leerComo<Material>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR(m.dobleCara);
    }
}

// Un material sin doble cara se sigue escribiendo en v3 (FMtC), identico al de
// antes: lo leen tambien los motores anteriores. Con doble cara sale FMtD.
PRUEBA(componentes_material_v3_sin_doble_cara) {
    Material m;
    Escritor out;
    escribirDatos(out, DatosComponente{m});
    const Bytes b = out.tomar();
    VERIFICAR(b.size() >= 4);
    VERIFICAR(std::string(b.begin(), b.begin() + 4) == "FMtC");

    m.dobleCara = true;
    Escritor out2;
    escribirDatos(out2, DatosComponente{m});
    const Bytes b2 = out2.tomar();
    VERIFICAR(std::string(b2.begin(), b2.begin() + 4) == "FMtD");
    VERIFICAR_IGUAL(b2.size(), b.size() + 1);
}

PRUEBA(componentes_camara_vieja) {
    Escritor out;
    out.f32(60.f);
    out.f32(0.5f);
    out.f32(500.f);
    out.f32(2.f);
    out.booleano(true);
    bool ok = false, fin = false;
    const CameraComponent c = leerComo<CameraComponent>(out.tomar(), &ok, &fin);
    VERIFICAR(ok && fin);
    VERIFICAR_IGUAL(c.fov, 60.f);
    VERIFICAR(c.vistaPrevia);
    VERIFICAR_IGUAL(c.proyeccion, std::int32_t(CameraComponent::Perspectiva));
}

PRUEBA(componentes_audio_sin_espacial) {
    Escritor out;
    out.cadena64("x.wav");
    out.f32(0.5f);
    out.booleano(true);
    out.booleano(false);
    bool ok = false, fin = false;
    const AudioSource a = leerComo<AudioSource>(out.tomar(), &ok, &fin);
    VERIFICAR(ok && fin);
    VERIFICAR(a.repetir);
    VERIFICAR(!a.espacial);
}

PRUEBA(componentes_rigidbody_versiones) {
    {  // sin marca
        Escritor out;
        out.f32(2.f);
        const float p[3] = {1, 2, 3}, q[4] = {0, 0, 0, 1};
        out.f32s(p, 3);
        out.f32s(q, 4);
        bool ok = false, fin = false;
        const RigidBody r = leerComo<RigidBody>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR_IGUAL(r.masa, 2.f);
        VERIFICAR(r.usarGravedad);
    }
    {  // v2: sin sensor
        Escritor out;
        out.u32(0x32444252u);
        out.u32(2);
        out.booleano(false);
        out.f32(1.f);
        const float p[3] = {0, 0, 0}, q[4] = {0, 0, 0, 1};
        out.f32s(p, 3);
        out.f32s(q, 4);
        out.booleano(false);
        out.f32(2.f);
        out.f32(0.1f);
        for (int i = 0; i < 6; ++i) out.booleano(i == 4);
        bool ok = false, fin = false;
        const RigidBody r = leerComo<RigidBody>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR(!r.activo);
        VERIFICAR(!r.usarGravedad);
        VERIFICAR_IGUAL(r.escalaGravedad, 2.f);
        VERIFICAR(r.congelarRotacion[1]);
        VERIFICAR(!r.sensor);
    }
    {  // version desconocida
        Escritor out;
        out.u32(0x32444252u);
        out.u32(9);
        out.booleano(true);
        bool ok = true;
        leerComo<RigidBody>(out.tomar(), &ok);
        VERIFICAR(!ok);
    }
}

PRUEBA(componentes_rigidbody_v4_condicional) {
    // Sin capa, ccd ni dormir cambiados se sigue escribiendo v3 (un motor
    // viejo la lee).
    RigidBody r;
    r.sensor = true;
    Escritor out;
    escribirDatos(out, DatosComponente{r});
    const Bytes b = out.tomar();
    VERIFICAR(b.size() >= 8);
    VERIFICAR_IGUAL(static_cast<int>(b[4]), 3);

    r.capa = 5;
    r.ccd = 2;
    r.puedeDormir = false;
    Escritor out2;
    escribirDatos(out2, DatosComponente{r});
    const Bytes b2 = out2.tomar();
    VERIFICAR_IGUAL(static_cast<int>(b2[4]), 4);
    VERIFICAR_IGUAL(b2.size(), b.size() + 3);
    VERIFICAR(idaYVuelta(r));

    bool ok = false, fin = false;
    const RigidBody leido = leerComo<RigidBody>(b2, &ok, &fin);
    VERIFICAR(ok && fin);
    VERIFICAR_IGUAL(static_cast<int>(leido.capa), 5);
    VERIFICAR_IGUAL(static_cast<int>(leido.ccd), 2);
    VERIFICAR(!leido.puedeDormir);
    VERIFICAR(leido.sensor);

    const RigidBody v3 = leerComo<RigidBody>(b, &ok, &fin);
    VERIFICAR(ok && fin);
    VERIFICAR_IGUAL(static_cast<int>(v3.capa), 0);
    VERIFICAR(v3.puedeDormir);

    Bytes malo = b2;
    malo[malo.size() - 3] = 40;  // capa fuera de rango
    leerComo<RigidBody>(malo, &ok);
    VERIFICAR(!ok);
}

PRUEBA(componentes_cubo_viejo) {
    // Sin "FCb2" ni marca de collider: radio y dos Transform viejos.
    Escritor out;
    out.f32(3.f);
    transformViejo(out, 1.f);
    transformViejo(out, 0.f);
    bool ok = false, fin = false;
    const CubeCollider c = leerComo<CubeCollider>(out.tomar(), &ok, &fin);
    VERIFICAR(ok && fin);
    VERIFICAR_IGUAL(c.semiEjes[0], 3.f);
    VERIFICAR_IGUAL(c.semiEjes[2], 3.f);
    VERIFICAR_IGUAL(c.base.transformPadre.posicion[0], 1.f);
    VERIFICAR(!c.base.visible);
}

PRUEBA(componentes_script_viejo_y_nuevo) {
    {
        Escritor out;
        out.cadena64("Scripts/Nave.cpp");
        out.cadena64("Nave");
        bool ok = false, fin = false;
        const Script s = leerComo<Script>(out.tomar(), &ok, &fin);
        VERIFICAR(ok && fin);
        VERIFICAR_IGUAL(s.clase, std::string("Nave"));
        VERIFICAR(s.valores.empty());
    }
    Script s;
    s.ruta = "Scripts/Nave.cpp";
    s.clase = "Nave";
    s.nombreComponente = "Nave";
    ValorCampo vida;
    vida.nombre = "vida";
    vida.tag = TagCampo::Entero;
    vida.entero = 100;
    ValorCampo puntos;
    puntos.nombre = "puntos";
    puntos.tag = TagCampo::Vec3s;
    puntos.vec3s = {{1, 2, 3}, {4, 5, 6}};
    ValorCampo arma;
    arma.nombre = "arma";
    arma.tag = TagCampo::Grupo;
    ValorCampo danio;
    danio.nombre = "danio";
    danio.tag = TagCampo::Doble;
    danio.doble = 2.5;
    arma.grupo = {danio};
    ValorCampo oleadas;
    oleadas.nombre = "oleadas";
    oleadas.tag = TagCampo::Grupos;
    oleadas.grupos = {{danio}, {danio}};
    s.valores = {vida, puntos, arma, oleadas};
    VERIFICAR(idaYVuelta(s));

    bool ok = false, fin = false;
    const Script leido = leerComo<Script>(bytesDe(s), &ok, &fin);
    VERIFICAR(ok && fin);
    VERIFICAR_IGUAL(leido.valores.size(), 4u);
    VERIFICAR_IGUAL(leido.valores[1].vec3s[1][2], 6.f);
    VERIFICAR_IGUAL(leido.valores[3].grupos[1][0].doble, 2.5);
    // Sin metadatos al escribir: se derivan de los valores.
    VERIFICAR_IGUAL(leido.metadatos.size(), 4u);
    VERIFICAR_IGUAL(leido.metadatos[2].subcampos.size(), 1u);
}

PRUEBA(componentes_script_corrupto) {
    Escritor out;
    out.u32(0x31535346u);
    out.u32(3);
    out.cadena64("a");
    out.cadena64("A");
    out.u32(1);
    out.cadena32("x");
    out.u8(99);  // tag inexistente
    bool ok = true;
    leerComo<Script>(out.tomar(), &ok);
    VERIFICAR(!ok);
}

PRUEBA(componentes_nombres) {
    VERIFICAR_IGUAL(nombreSimpleTipo("class Transform"), std::string("Transform"));
    VERIFICAR_IGUAL(nombreSimpleTipo("struct funshi::Light"), std::string("Light"));
    VERIFICAR_IGUAL(nombreSimpleTipo("Camera"), std::string("CameraComponent"));
    VERIFICAR_IGUAL(tiposSoportados().size(), 20u);
    VERIFICAR_IGUAL(tiposDelMotor().size(), 37u);
    DatosComponente d;
    VERIFICAR(!componentePorDefecto("Skybox", d));
    VERIFICAR(componentePorDefecto("class CubeCollider", d));
    VERIFICAR(std::holds_alternative<CubeCollider>(d));
}

PRUEBA(componentes_propiedades_escena_formato) {
    PropiedadesEscena p;
    p.luzAmbiente[1] = 0.4f;
    p.nieblaActiva = true;
    p.nieblaInicio = 10.f;
    p.gravedad[1] = -3.f;
    p.fondo2DPropio = true;
    p.fondo2D[2] = 0.9f;
    const Bytes b = bytesDe(p);
    // Marca, version y largo, mas 58 bytes de datos.
    VERIFICAR_IGUAL(b.size(), 12u + 58u);
    Lector cabecera(b);
    VERIFICAR_IGUAL(cabecera.u32(), 0x31505345u);
    VERIFICAR_IGUAL(cabecera.u32(), 1u);
    VERIFICAR_IGUAL(cabecera.u32(), 58u);
    bool ok = false, fin = false;
    const PropiedadesEscena leida = leerComo<PropiedadesEscena>(b, &ok, &fin);
    VERIFICAR(ok);
    VERIFICAR(fin);
    VERIFICAR_IGUAL(leida.luzAmbiente[1], 0.4f);
    VERIFICAR(leida.nieblaActiva);
    VERIFICAR_IGUAL(leida.nieblaInicio, 10.f);
    VERIFICAR_IGUAL(leida.gravedad[1], -3.f);
    VERIFICAR(leida.fondo2DPropio);
    VERIFICAR_IGUAL(leida.fondo2D[2], 0.9f);
}

PRUEBA(componentes_propiedades_escena_version_nueva) {
    // Una version futura con 6 bytes mas: se leen los conocidos y se saltan
    // los demas.
    Bytes b = bytesDe(PropiedadesEscena{});
    Escritor largo;
    largo.u32(58u + 6u);
    const Bytes l = largo.tomar();
    std::copy(l.begin(), l.end(), b.begin() + 8);
    b[4] = 2;
    b.insert(b.end(), 6, 0xAB);
    b.push_back(0x77);  // lo que sigue al componente
    Lector in(b);
    DatosComponente d = PropiedadesEscena{};
    leerDatos(in, d);
    VERIFICAR(in.ok());
    VERIFICAR_IGUAL(in.restante(), 1u);
    VERIFICAR_IGUAL(in.u8(), 0x77u);
}

PRUEBA(componentes_propiedades_escena_danado) {
    Bytes malaMarca = bytesDe(PropiedadesEscena{});
    malaMarca[0] = 0;
    bool ok = true;
    leerComo<PropiedadesEscena>(malaMarca, &ok);
    VERIFICAR(!ok);

    Bytes cortado = bytesDe(PropiedadesEscena{});
    cortado.resize(30);
    ok = true;
    leerComo<PropiedadesEscena>(cortado, &ok);
    VERIFICAR(!ok);
}

PRUEBA(componentes_canvas_con_valores) {
    Canvas c;
    c.orden = -3;
    c.modoEscalado = 0;
    c.referencia[0] = 1280.f;
    c.mezcla = 1.f;
    c.factorFijo = 2.f;
    VERIFICAR(idaYVuelta(c));
    const Canvas leido = leerComo<Canvas>(bytesDe(c));
    VERIFICAR_IGUAL(leido.orden, -3);
    VERIFICAR_IGUAL(leido.modoEscalado, std::uint8_t(0));
    VERIFICAR_IGUAL(leido.referencia[0], 1280.f);
    VERIFICAR_IGUAL(leido.factorFijo, 2.f);
    VERIFICAR_IGUAL(leido.modo, std::uint8_t(0));
    VERIFICAR_IGUAL(leido.camara, std::string());
    VERIFICAR_IGUAL(leido.distancia, 5.f);
    VERIFICAR_IGUAL(leido.pixelesPorUnidad, 100.f);

    RectTransformUI r;
    r.anclaMin[0] = 0.f;
    r.anclaMax[0] = 1.f;
    r.pivote[1] = 1.f;
    r.posicion[1] = -12.f;
    r.tamano[0] = -40.f;
    const RectTransformUI rl = leerComo<RectTransformUI>(bytesDe(r));
    VERIFICAR_IGUAL(rl.anclaMax[0], 1.f);
    VERIFICAR_IGUAL(rl.pivote[1], 1.f);
    VERIFICAR_IGUAL(rl.posicion[1], -12.f);
    VERIFICAR_IGUAL(rl.tamano[0], -40.f);

    ImagenUI i;
    i.rutaTextura = "Assets/ui/fondo.png";
    i.color[3] = 0.5f;
    i.bloqueaRaton = false;
    const ImagenUI il = leerComo<ImagenUI>(bytesDe(i));
    VERIFICAR_IGUAL(il.rutaTextura, std::string("Assets/ui/fondo.png"));
    VERIFICAR_IGUAL(il.color[3], 0.5f);
    VERIFICAR(!il.bloqueaRaton);

    TextoUI t;
    t.texto = "Vidas: 3";
    t.tamanoFuente = 32.f;
    t.alineacion = 2;
    t.ajustarLinea = true;
    const TextoUI tl = leerComo<TextoUI>(bytesDe(t));
    VERIFICAR_IGUAL(tl.texto, std::string("Vidas: 3"));
    VERIFICAR_IGUAL(tl.tamanoFuente, 32.f);
    VERIFICAR_IGUAL(tl.alineacion, std::uint8_t(2));
    VERIFICAR(tl.ajustarLinea);

    BotonUI b;
    b.interactivo = false;
    b.colorSobre[0] = 0.9f;
    const BotonUI bl = leerComo<BotonUI>(bytesDe(b));
    VERIFICAR(!bl.interactivo);
    VERIFICAR_IGUAL(bl.colorSobre[0], 0.9f);

    PanelUI p;
    p.color[0] = 0.3f;
    VERIFICAR(idaYVuelta(p));
}

PRUEBA(componentes_canvas_formato) {
    const Bytes b = bytesDe(PanelUI{});
    // Marca, version y largo, mas color (16) y bloqueaRaton (1).
    VERIFICAR_IGUAL(b.size(), 12u + 17u);
    Lector cabecera(b);
    VERIFICAR_IGUAL(cabecera.u32(), 0x31554E50u);
    VERIFICAR_IGUAL(cabecera.u32(), 1u);
    VERIFICAR_IGUAL(cabecera.u32(), 17u);

    // El texto lleva su largo dentro del bloque.
    TextoUI t;
    t.texto = "abc";
    const Bytes bt = bytesDe(t);
    Lector texto(bt);
    texto.u32();
    texto.u32();
    VERIFICAR_IGUAL(texto.u32(), 4u + 3u + 4u + 16u + 1u + 1u);
}

PRUEBA(componentes_canvas_version_nueva) {
    // Un TextoUI de una version futura con 5 bytes mas: se leen los campos
    // conocidos y se saltan los demas.
    TextoUI t;
    t.texto = "Hola";
    Bytes b = bytesDe(t);
    Lector cabecera(b);
    cabecera.u32();
    cabecera.u32();
    const std::uint32_t largo = cabecera.u32();
    Escritor nuevo;
    nuevo.u32(largo + 5u);
    const Bytes l = nuevo.tomar();
    std::copy(l.begin(), l.end(), b.begin() + 8);
    b[4] = 2;
    b.insert(b.end(), 5, 0xCD);
    b.push_back(0x66);  // lo que sigue al componente
    Lector in(b);
    DatosComponente d = TextoUI{};
    leerDatos(in, d);
    VERIFICAR(in.ok());
    VERIFICAR_IGUAL(std::get<TextoUI>(d).texto, std::string("Hola"));
    VERIFICAR_IGUAL(in.restante(), 1u);
    VERIFICAR_IGUAL(in.u8(), 0x66u);
}

PRUEBA(componentes_canvas_danado) {
    Bytes malaMarca = bytesDe(Canvas{});
    malaMarca[0] = 0;
    bool ok = true;
    leerComo<Canvas>(malaMarca, &ok);
    VERIFICAR(!ok);

    Bytes cortado = bytesDe(ImagenUI{});
    cortado.resize(14);
    ok = true;
    leerComo<ImagenUI>(cortado, &ok);
    VERIFICAR(!ok);

    // Un largo menor que los campos: bloque danado.
    Bytes corto = bytesDe(RectTransformUI{});
    corto[8] = 8;
    ok = true;
    leerComo<RectTransformUI>(corto, &ok);
    VERIFICAR(!ok);
}

PRUEBA(componentes_canvas_camara_y_mundo) {
    Canvas c;
    c.modo = 1;
    c.camara = "Camara secundaria";
    c.distancia = 2.5f;
    c.pixelesPorUnidad = 250.f;
    VERIFICAR(idaYVuelta(c));
    const Canvas leido = leerComo<Canvas>(bytesDe(c));
    VERIFICAR_IGUAL(leido.modo, std::uint8_t(1));
    VERIFICAR_IGUAL(leido.camara, std::string("Camara secundaria"));
    VERIFICAR_IGUAL(leido.distancia, 2.5f);
    VERIFICAR_IGUAL(leido.pixelesPorUnidad, 250.f);
}

// Un Canvas guardado antes de los modos Camara y Mundo no trae sus campos:
// carga con los valores por defecto.
PRUEBA(componentes_canvas_sin_campos_de_camara_y_mundo) {
    Canvas c;
    c.orden = 7;
    Bytes bytes = bytesDe(c);
    // Cabecera: marca, version y largo (u32 cada uno). Los campos nuevos son
    // el largo de la cadena vacia y dos floats: 12 bytes al final.
    VERIFICAR(bytes.size() > 24);
    const std::size_t nuevos = 12;
    bytes.resize(bytes.size() - nuevos);
    std::uint32_t largo = 0;
    for (int i = 0; i < 4; ++i)
        largo |= static_cast<std::uint32_t>(bytes[8 + i]) << (8 * i);
    largo -= static_cast<std::uint32_t>(nuevos);
    for (int i = 0; i < 4; ++i)
        bytes[8 + i] = static_cast<std::uint8_t>((largo >> (8 * i)) & 0xFFu);
    bool ok = true;
    const Canvas leido = leerComo<Canvas>(bytes, &ok);
    VERIFICAR(ok);
    VERIFICAR_IGUAL(leido.orden, 7);
    VERIFICAR_IGUAL(leido.camara, std::string());
    VERIFICAR_IGUAL(leido.distancia, 5.f);
    VERIFICAR_IGUAL(leido.pixelesPorUnidad, 100.f);
}

// ---- EfectoPantalla ----

namespace {
EfectoPantalla efectoDeZona() {
    EfectoPantalla f;
    f.shader = "Shaders/recuerdo.frag";
    f.modo = EfectoPantalla::Zona;
    f.camara = "Camara jugador";
    f.forma = EfectoPantalla::Esfera;
    f.tamano[0] = 6.5f;
    f.distanciaMezcla = 1.5f;
    f.prioridad = 3;
    f.orden = -2;
    f.intensidad = 0.75f;
    f.fundidoEntrada = 0.5f;
    f.fundidoSalida = 1.25f;
    f.previsualizarEnEditor = false;
    ParametroEfecto fuerza;
    fuerza.nombre = "uFuerza";
    fuerza.valor[0] = 0.4f;
    ParametroEfecto tinte;
    tinte.nombre = "uTinte";
    tinte.tipo = ParametroEfecto::ColorRGBA;
    tinte.valor[0] = 1.f;
    tinte.valor[1] = 0.5f;
    tinte.valor[2] = 0.25f;
    tinte.valor[3] = 0.8f;
    ParametroEfecto ruido;
    ruido.nombre = "uRuido";
    ruido.tipo = ParametroEfecto::Textura;
    ruido.ruta = "Texturas/ruido.png";
    f.parametros = {fuerza, tinte, ruido};
    return f;
}
}  // namespace

PRUEBA(componentes_efecto_pantalla_por_defecto) {
    DatosComponente d;
    VERIFICAR(componentePorDefecto("EfectoPantalla", d));
    VERIFICAR_IGUAL(std::string(nombreTipoDe(d)), std::string("EfectoPantalla"));
    const EfectoPantalla& f = std::get<EfectoPantalla>(d);
    VERIFICAR_IGUAL(f.modo, std::uint8_t(EfectoPantalla::Camara));
    VERIFICAR_IGUAL(f.intensidad, 1.f);
    VERIFICAR(f.previsualizarEnEditor);
    VERIFICAR(f.parametros.empty());
    VERIFICAR(idaYVuelta(f));
    const auto& soportados = tiposSoportados();
    VERIFICAR(std::find(soportados.begin(), soportados.end(), "EfectoPantalla") != soportados.end());
    const auto& delMotor = tiposDelMotor();
    VERIFICAR(std::find(delMotor.begin(), delMotor.end(), "EfectoPantalla") != delMotor.end());
}

PRUEBA(componentes_efecto_pantalla_con_valores) {
    const EfectoPantalla f = efectoDeZona();
    VERIFICAR(idaYVuelta(f));
    bool ok = false, fin = false;
    const EfectoPantalla leido = leerComo<EfectoPantalla>(bytesDe(f), &ok, &fin);
    VERIFICAR(ok);
    VERIFICAR(fin);
    VERIFICAR_IGUAL(leido.shader, std::string("Shaders/recuerdo.frag"));
    VERIFICAR_IGUAL(leido.modo, std::uint8_t(EfectoPantalla::Zona));
    VERIFICAR_IGUAL(leido.camara, std::string("Camara jugador"));
    VERIFICAR_IGUAL(leido.forma, std::uint8_t(EfectoPantalla::Esfera));
    VERIFICAR_IGUAL(leido.tamano[0], 6.5f);
    VERIFICAR_IGUAL(leido.distanciaMezcla, 1.5f);
    VERIFICAR_IGUAL(leido.prioridad, 3);
    VERIFICAR_IGUAL(leido.orden, -2);
    VERIFICAR_IGUAL(leido.intensidad, 0.75f);
    VERIFICAR_IGUAL(leido.fundidoEntrada, 0.5f);
    VERIFICAR_IGUAL(leido.fundidoSalida, 1.25f);
    VERIFICAR(!leido.previsualizarEnEditor);
    VERIFICAR_IGUAL(leido.parametros.size(), 3u);
    VERIFICAR_IGUAL(leido.parametros[0].nombre, std::string("uFuerza"));
    VERIFICAR_IGUAL(leido.parametros[0].valor[0], 0.4f);
    VERIFICAR_IGUAL(leido.parametros[1].tipo, std::uint8_t(ParametroEfecto::ColorRGBA));
    VERIFICAR_IGUAL(leido.parametros[1].valor[3], 0.8f);
    VERIFICAR_IGUAL(leido.parametros[2].tipo, std::uint8_t(ParametroEfecto::Textura));
    VERIFICAR_IGUAL(leido.parametros[2].ruta, std::string("Texturas/ruido.png"));
}

PRUEBA(componentes_efecto_pantalla_formato) {
    const Bytes b = bytesDe(EfectoPantalla{});
    Lector cabecera(b);
    VERIFICAR_IGUAL(cabecera.u32(), 0x31504645u);  // "EFP1"
    VERIFICAR_IGUAL(cabecera.u32(), 1u);
    // shader y camara vacios (4 + 4), modo y forma (1 + 1), tamano (12),
    // mezcla (4), prioridad y orden (4 + 4), intensidad y fundidos (12),
    // previsualizar (1) y cantidad de parametros (4).
    VERIFICAR_IGUAL(cabecera.u32(), 4u + 1u + 4u + 1u + 12u + 4u + 8u + 12u + 1u + 4u);
}

PRUEBA(componentes_efecto_pantalla_danado) {
    Bytes malaMarca = bytesDe(EfectoPantalla{});
    malaMarca[0] = 0;
    bool ok = true;
    leerComo<EfectoPantalla>(malaMarca, &ok);
    VERIFICAR(!ok);

    Bytes cortado = bytesDe(efectoDeZona());
    cortado.resize(cortado.size() - 6);
    ok = true;
    leerComo<EfectoPantalla>(cortado, &ok);
    VERIFICAR(!ok);

    // Mas parametros que el tope: se rechaza sin reservar memoria.
    EfectoPantalla muchos;
    muchos.parametros.resize(65);
    ok = true;
    leerComo<EfectoPantalla>(bytesDe(muchos), &ok);
    VERIFICAR(!ok);
}

PRUEBA(componentes_efecto_pantalla_version_nueva) {
    // Un efecto de una version futura con 3 bytes mas al final del bloque: se
    // leen los campos conocidos y se saltan los demas.
    Bytes b = bytesDe(efectoDeZona());
    Lector cabecera(b);
    cabecera.u32();
    cabecera.u32();
    const std::uint32_t largo = cabecera.u32();
    Escritor nuevo;
    nuevo.u32(largo + 3u);
    const Bytes l = nuevo.tomar();
    std::copy(l.begin(), l.end(), b.begin() + 8);
    b[4] = 2;
    b.insert(b.end(), 3, 0xAB);
    b.push_back(0x66);
    Lector in(b);
    DatosComponente d = EfectoPantalla{};
    leerDatos(in, d);
    VERIFICAR(in.ok());
    VERIFICAR_IGUAL(std::get<EfectoPantalla>(d).parametros.size(), 3u);
    VERIFICAR_IGUAL(in.u8(), 0x66u);
}
