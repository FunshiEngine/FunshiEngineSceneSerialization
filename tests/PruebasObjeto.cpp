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
#include <cstdio>
#include <cstring>

#include "Ayuda.h"
#include "Prueba.h"
#include "funshi/escena/Objeto.h"

using namespace funshi::escena;

namespace {

// Encabezado de un .db escrito a mano, como lo deja el motor.
void encabezado(Escritor& out, std::int32_t id, const char* nombre, std::uint64_t componentes) {
    out.booleano(false);  // sin TransformOrigin
    out.booleano(true);
    out.i32(id);
    out.i32(1);
    char buffer[25] = {};
    std::snprintf(buffer, sizeof(buffer), "%s", nombre);
    out.crudo(buffer, 25);
    out.u64(componentes);
}

void componente(Escritor& out, const char* tipo, const DatosComponente& d) {
    out.cadena64(tipo);
    escribirDatos(out, d);
}

void tag(Escritor& out, const std::string& t) {
    out.u32(0x31474154u);
    out.u32(1);
    out.cadena32(t);
}

}  // namespace

PRUEBA(objeto_nuevo_ida_y_vuelta) {
    Objeto o = objetoNuevo(7, "Jugador");
    o.agregar(Model{"Modelos/heroe.obj"});
    o.tag = "Player";
    const Bytes b = escribirObjeto(o);
    Resultado<Objeto> r = leerObjeto(b);
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    VERIFICAR_IGUAL(r->id, 7);
    VERIFICAR_IGUAL(r->nombre(), std::string("Jugador"));
    VERIFICAR_IGUAL(r->tag, std::string("Player"));
    VERIFICAR_IGUAL(r->componentes.size(), 2u);
    VERIFICAR(escribirObjeto(*r) == b);
}

PRUEBA(objeto_nombre_crudo_se_conserva) {
    Escritor out;
    out.booleano(false);
    out.booleano(true);
    out.i32(3);
    out.i32(1);
    char buffer[25];
    std::memset(buffer, 'z', sizeof(buffer));
    std::memcpy(buffer, "Caja\0", 5);
    out.crudo(buffer, 25);
    out.u64(0);
    tag(out, "Untagged");
    const Bytes b = out.tomar();
    Resultado<Objeto> r = leerObjeto(b);
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    VERIFICAR_IGUAL(r->nombre(), std::string("Caja"));
    VERIFICAR(escribirObjeto(*r) == b);
}

PRUEBA(objeto_sin_tag_es_untagged) {
    Escritor out;
    encabezado(out, 1, "A", 1);
    componente(out, "Transform", Transform{});
    Resultado<Objeto> r = leerObjeto(out.tomar());
    VERIFICAR_OK(r);
    if (r.ok()) VERIFICAR_IGUAL(r->tag, std::string("Untagged"));
}

PRUEBA(objeto_transform_origen) {
    Objeto o = objetoNuevo(2, "Hijo");
    Transform padre;
    padre.posicion[1] = 10.f;
    o.transformOrigen = padre;
    Resultado<Objeto> r = leerObjeto(escribirObjeto(o));
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    VERIFICAR(r->transformOrigen.has_value());
    if (r->transformOrigen) VERIFICAR_IGUAL(r->transformOrigen->posicion[1], 10.f);
}

PRUEBA(objeto_colliders_se_sincronizan) {
    Objeto o = objetoNuevo(4, "Caja");
    o.datos<Transform>()->posicion[0] = 5.f;
    o.agregar(CubeCollider{});
    Resultado<Objeto> r = leerObjeto(escribirObjeto(o));
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    const CubeCollider* c = r->datos<CubeCollider>();
    VERIFICAR(c != nullptr);
    if (c) VERIFICAR_IGUAL(c->base.transformPadre.posicion[0], 5.f);
}

PRUEBA(objeto_componente_desconocido_queda_opaco) {
    Escritor out;
    encabezado(out, 9, "Cielo", 3);
    componente(out, "Transform", Transform{});
    // Skybox: la biblioteca no lo conoce; bytes cualquiera.
    out.cadena64("Skybox");
    for (int i = 0; i < 37; ++i) out.u8(static_cast<std::uint8_t>(i * 7));
    out.cadena64("Light");
    escribirDatos(out, Light{});
    tag(out, "Fondo");
    const Bytes b = out.tomar();

    Resultado<Objeto> r = leerObjeto(b);
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    VERIFICAR_IGUAL(r->componentes.size(), 1u);
    VERIFICAR_IGUAL(r->cantidadOpacos, 2u);
    VERIFICAR_IGUAL(r->primerTipoOpaco, std::string("Skybox"));
    VERIFICAR_IGUAL(r->tag, std::string("Fondo"));
    // Sin cambios, se escribe igual byte por byte.
    VERIFICAR(escribirObjeto(*r) == b);

    // Con un componente nuevo, va antes de los opacos y la cuenta sube.
    r->agregar(Color{});
    Resultado<Objeto> otra = leerObjeto(escribirObjeto(*r));
    VERIFICAR_OK(otra);
    if (!otra.ok()) return;
    VERIFICAR_IGUAL(otra->componentes.size(), 2u);
    VERIFICAR_IGUAL(otra->cantidadOpacos, 2u);
    VERIFICAR(otra->bytesOpacos == r->bytesOpacos);
}

PRUEBA(objeto_opaco_sin_tag) {
    Escritor out;
    encabezado(out, 9, "X", 1);
    out.cadena64("Grid");
    for (int i = 0; i < 9; ++i) out.u8(1);
    const Bytes b = out.tomar();
    Resultado<Objeto> r = leerObjeto(b);
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    VERIFICAR_IGUAL(r->bytesOpacos.size(), 8u + 4u + 9u);
    VERIFICAR_IGUAL(r->tag, std::string("Untagged"));
}

PRUEBA(objeto_corruptos_dan_error) {
    Objeto o = objetoNuevo(1, "A");
    o.agregar(Script{});
    const Bytes bueno = escribirObjeto(o);
    // Cualquier recorte da error, nunca un cuelgue ni un objeto a medias.
    for (std::size_t n = 0; n + 1 < bueno.size(); ++n) {
        Bytes recortado(bueno.begin(), bueno.begin() + static_cast<std::ptrdiff_t>(n));
        Resultado<Objeto> r = leerObjeto(recortado);
        // Cortar justo antes del tag deja un objeto valido sin tag.
        if (r.ok() && r->tag != "Untagged") prueba::fallar(__FILE__, __LINE__, "recorte aceptado");
    }
    Bytes basura = bueno;
    basura.push_back(0);
    VERIFICAR(!leerObjeto(basura).ok());

    Escritor out;
    encabezado(out, 1, "A", 1000000000ull);
    VERIFICAR(!leerObjeto(out.tomar()).ok());
}

PRUEBA(objeto_quitar_y_buscar) {
    Objeto o = objetoNuevo(1, "A");
    o.agregar(Light{});
    VERIFICAR(o.buscar("Light") != nullptr);
    VERIFICAR(o.buscar("class Light") != nullptr);
    VERIFICAR(o.quitar("Light"));
    VERIFICAR(!o.quitar("Light"));
    o.ponerNombre(std::string(40, 'n'));
    VERIFICAR_IGUAL(o.nombre().size(), 40u);
    o.ponerNombre(std::string(300, 'm'));
    VERIFICAR_IGUAL(o.nombre().size(), kLargoNombreMaximo - 1);
}

PRUEBA(objeto_fob2_nam1_y_opaco_intermedio) {
    Objeto o = objetoNuevo(7, "btn_opc_musica_partida_acento");
    o.formato = FormatoObjeto::FOB2;
    o.tag = "BotonUI";
    Transform origen;
    origen.posicion[0] = 1.0f;
    origen.posicion[1] = 2.0f;
    origen.posicion[2] = 3.0f;
    o.transformOrigen = origen;
    Color col;
    col.rgb[0] = 0.2f;
    col.rgb[1] = 0.5f;
    col.rgb[2] = 0.8f;
    o.agregar(col);
    o.opacosFob2.push_back({"ComponenteFuturo", Bytes{1, 2, 3, 4, 5}});

    const Bytes bin = escribirObjeto(o);
    VERIFICAR(bin.size() >= 12 && bin[0] == 'F' && bin[1] == 'O' && bin[2] == 'B' && bin[3] == '2');

    Resultado<Objeto> leido = leerObjeto(bin);
    VERIFICAR_OK(leido);
    if (!leido.ok()) return;
    VERIFICAR(leido->formato == FormatoObjeto::FOB2);
    VERIFICAR_IGUAL(leido->nombre(), std::string("btn_opc_musica_partida_acento"));
    VERIFICAR_IGUAL(leido->tag, std::string("BotonUI"));
    VERIFICAR(leido->transformOrigen.has_value());
    VERIFICAR(leido->datos<Color>() != nullptr);
    VERIFICAR_IGUAL(leido->opacosFob2.size(), 1u);
    VERIFICAR_IGUAL(leido->opacosFob2[0].nombreTipo, std::string("ComponenteFuturo"));
    VERIFICAR_IGUAL(leido->opacosFob2[0].payload.size(), 5u);
}
