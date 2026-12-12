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
#ifndef FUNSHI_ESCENA_COMPONENTES_H
#define FUNSHI_ESCENA_COMPONENTES_H

#include <array>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "funshi/escena/Bytes.h"

namespace funshi::escena {

// Datos de cada componente, tal como los guarda el motor (FunshiEngineOpenGL
// v0.6.3). Los valores por defecto son los del constructor del componente en
// el motor y las rutas se guardan como estan en disco (relativas a la raiz de
// assets del proyecto, o absolutas en escenas viejas): la biblioteca no las
// convierte.

struct Transform {
    float posicion[3] = {0.f, 0.f, 0.f};
    float escala[3] = {1.f, 1.f, 1.f};
    // Angulo en grados y eje: {angulo, x, y, z}.
    float rotacion[4] = {0.f, 0.f, 0.f, 0.f};
    bool congelarHijos = false;
};

struct Color {
    float rgb[3] = {0.f, 0.f, 0.f};
};

struct Model {
    std::string ruta;
};

struct Material {
    float ambiente[4] = {0.25f, 0.25f, 0.25f, 1.f};
    float difuso[4] = {1.f, 1.f, 1.f, 1.f};
    float especular[4] = {0.5f, 0.5f, 0.5f, 1.f};
    float emision[4] = {0.f, 0.f, 0.f, 1.f};
    float brillo = 32.f;
    std::string mapaDifuso;
    std::string mapaEspecular;
    std::string mapaNormal;
    std::string mapaEmision;
    float uvEscala[2] = {1.f, 1.f};
    float uvDesplazamiento[2] = {0.f, 0.f};
};

struct SpriteRenderer {
    float tinte[4] = {1.f, 1.f, 1.f, 1.f};
    float tamano[2] = {1.f, 1.f};
    float uvRect[4] = {0.f, 0.f, 1.f, 1.f};
    std::string textura;
    bool filtroCercano = false;
};

struct CameraComponent {
    enum Proyeccion : std::int32_t { Perspectiva = 0, Ortografica = 1 };
    float fov = 45.f;
    float cerca = 0.1f;
    float lejos = 1000.f;
    float velocidad = 5.f;
    bool vistaPrevia = false;  // "pintar" en el motor
    std::int32_t proyeccion = Perspectiva;
    float tamanoOrto = 5.f;
};

struct Light {
    enum Tipo : std::int32_t { Direccional = 0, Puntual = 1, Foco = 2 };
    std::int32_t tipo = Direccional;
    float ambiente[3] = {0.1f, 0.1f, 0.1f};
    float difusa[3] = {1.f, 1.f, 1.f};
    float especular[3] = {1.f, 1.f, 1.f};
    float constante = 1.f;
    float lineal = 0.09f;
    float cuadratica = 0.032f;
    float anguloCono = 45.f;
};

struct AudioSource {
    std::string clip;
    float volumen = 1.f;
    bool repetir = false;
    bool autoReproducir = false;
    bool espacial = false;
};

struct RigidBody {
    bool activo = true;
    float masa = 1.f;
    float posicion[3] = {0.f, 0.f, 0.f};
    float rotacion[4] = {0.f, 0.f, 0.f, 1.f};  // cuaternion x, y, z, w
    bool usarGravedad = true;
    float escalaGravedad = 1.f;
    float friccion = 0.5f;
    bool congelarPosicion[3] = {false, false, false};
    bool congelarRotacion[3] = {false, false, false};
    bool sensor = false;
};

// Parte comun de los colisionadores. `transformPadre` es la copia del
// Transform del objeto que el motor guarda dentro del collider (y que al
// cargar pisa el Transform del objeto): al escribir, la biblioteca la
// sincroniza con el Transform del objeto, como hace el motor.
struct Collider {
    bool visible = false;
    float radio = 5.f;
    Transform transformPadre;
    Transform desplazamiento;
};

struct CubeCollider {
    Collider base;
    float semiEjes[3] = {5.f, 5.f, 5.f};
};

struct EsfereCollider {
    Collider base;
};

// Tipos de valor de un campo SerializeField (ReflejoScripts::TagTipo).
enum class TagCampo : std::uint8_t {
    Entero = 0,
    Flotante,
    Doble,
    Booleano,
    Texto,
    Vec3,
    Enteros,
    Flotantes,
    Dobles,
    Booleanos,
    Textos,
    Vec3s,
    Grupo,
    Grupos,
    Objeto,
    Objetos,
    Componente
};
constexpr std::uint8_t kUltimoTagCampo = static_cast<std::uint8_t>(TagCampo::Componente);
const char* nombreTagCampo(TagCampo tag);
bool tagCampoDesdeNombre(const std::string& nombre, TagCampo& tag);

using Vec3 = std::array<float, 3>;

// Valor de un campo SerializeField. Solo se usa el miembro que corresponde a
// `tag`: Texto, Objeto y Componente usan `texto`; Textos y Objetos usan
// `textos`.
struct ValorCampo {
    std::string nombre;
    TagCampo tag = TagCampo::Entero;
    std::int32_t entero = 0;
    float flotante = 0.f;
    double doble = 0.0;
    bool booleano = false;
    std::string texto;
    Vec3 vec3 = {0.f, 0.f, 0.f};
    std::vector<std::int32_t> enteros;
    std::vector<float> flotantes;
    std::vector<double> dobles;
    std::vector<bool> booleanos;
    std::vector<std::string> textos;
    std::vector<Vec3> vec3s;
    std::vector<ValorCampo> grupo;
    std::vector<std::vector<ValorCampo>> grupos;
};

// Metadatos de un campo (lo que el inspector muestra sin cargar el script).
struct DefCampo {
    std::string nombre;
    TagCampo tag = TagCampo::Entero;
    std::vector<DefCampo> subcampos;
};

struct Script {
    std::string ruta;
    std::string clase;
    std::vector<ValorCampo> valores;
    std::string nombreComponente;
    // Si esta vacio al escribir, se deriva de `valores` (igual que el motor).
    std::vector<DefCampo> metadatos;
};

// Propiedades de la escena: viven solo en la raiz ("Scene", ObjectN0.db) y
// se escriben como su ultimo componente. El bloque lleva marca, version y
// largo, asi un lector viejo puede saltar los campos que agreguen versiones
// nuevas.
struct PropiedadesEscena {
    float luzAmbiente[3] = {0.15f, 0.15f, 0.15f};
    bool nieblaActiva = false;
    float nieblaColor[3] = {0.78f, 0.72f, 0.60f};
    float nieblaInicio = 22.f;
    float nieblaFin = 95.f;
    float gravedad[3] = {0.f, -9.81f, 0.f};
    // En 2D, si es false, el fondo es el del perfil de apariencia del editor.
    bool fondo2DPropio = false;
    float fondo2D[3] = {0.1f, 0.1f, 0.1f};
};

using DatosComponente =
    std::variant<Transform, Color, Model, Material, SpriteRenderer, CameraComponent, Light,
                 AudioSource, RigidBody, CubeCollider, EsfereCollider, Script,
                 PropiedadesEscena>;

// Un componente con el nombre de tipo con que se guarda en el .db.
struct Componente {
    // Nombre persistido. Puede traer prefijos de otra plataforma ("class
    // Transform" escrito por MSVC); `tipo()` devuelve el nombre simple.
    std::string nombreTipo;
    DatosComponente datos;

    std::string tipo() const;
};

// Nombre de tipo con que el motor registra cada alternativa de DatosComponente.
const char* nombreTipoDe(const DatosComponente& datos);
// Normaliza un nombre persistido al nombre simple: quita "class "/"struct " y
// namespaces, como nombreSimpleTipo del motor.
std::string nombreSimpleTipo(const std::string& nombre);
// Componente con los valores por defecto del motor para un nombre de tipo.
// False si la biblioteca no conoce ese tipo.
bool componentePorDefecto(const std::string& tipo, DatosComponente& salida);
// Nombres de tipo que la biblioteca sabe leer y escribir.
const std::vector<std::string>& tiposSoportados();
// Nombres de todos los componentes que registra el motor v0.6.3 (los
// soportados y los que la biblioteca todavia guarda como bloque opaco).
const std::vector<std::string>& tiposDelMotor();

// Codecs de cada componente: solo el bloque de datos, sin el nombre de tipo.
// Leen todas las versiones que conoce el motor y escriben la ultima.
void escribirDatos(Escritor& out, const DatosComponente& datos);
// Lee el bloque de un tipo soportado. `datos` debe venir con la alternativa
// del tipo ya elegida (ver componentePorDefecto). Un error queda en `in`.
void leerDatos(Lector& in, DatosComponente& datos);

// Metadatos derivados de los valores, como hace el motor cuando no hay otros.
std::vector<DefCampo> metadatosDesdeValores(const std::vector<ValorCampo>& valores);

void escribirTransform(Escritor& out, const Transform& t);
Transform leerTransform(Lector& in);

}  // namespace funshi::escena

#endif
