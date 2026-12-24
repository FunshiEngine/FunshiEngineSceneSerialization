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
    // Doble cara: el motor no descarta sus caras traseras aunque el proyecto
    // tenga prendido ese descarte (hojas, telas, planos vistos de los dos lados).
    bool dobleCara = false;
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
    // v4 (solo se escribe si alguno no es el de por defecto: un motor viejo
    // rechaza una version que no conoce).
    std::uint8_t capa = 0;        // capa de colision, 0..31
    std::uint8_t ccd = 0;         // 0 apagado, 1 siempre, 2 automatico
    bool puedeDormir = true;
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

// ---- Interfaz (Canvas) ----
//
// Un Canvas es un objeto con el componente Canvas; sus elementos son objetos
// hijos (a cualquier profundidad) con RectTransformUI y un componente visual.
// Cada bloque lleva marca, version y largo, como PropiedadesEscena, asi un
// lector viejo salta los campos que agreguen versiones nuevas. Los colores
// son RGBA de 0 a 1.

struct Canvas {
    // 0 Pantalla, 1 Camara, 2 Mundo.
    std::uint8_t modo = 0;
    // Orden entre canvas: el mayor se dibuja encima.
    std::int32_t orden = 0;
    // 0 pixeles constantes, 1 escalar con la pantalla.
    std::uint8_t modoEscalado = 1;
    float referencia[2] = {1920.f, 1080.f};
    // 0 sigue al ancho, 1 al alto.
    float mezcla = 0.5f;
    // Con pixeles constantes.
    float factorFijo = 1.f;
    // Modo Camara: nombre del objeto con la camara delante de la que se
    // dibuja (vacio: la camara activa del juego) y distancia del plano a esa
    // camara, en unidades de mundo.
    std::string camara;
    float distancia = 5.f;
    // Modo Mundo: cuantos pixeles de referencia entran en una unidad de mundo.
    float pixelesPorUnidad = 100.f;
};

// Rectangulo de un elemento respecto al de su padre. Fracciones de 0 a 1
// desde arriba a la izquierda; posicion y tamano en pixeles de referencia.
struct RectTransformUI {
    float anclaMin[2] = {0.5f, 0.5f};
    float anclaMax[2] = {0.5f, 0.5f};
    float pivote[2] = {0.5f, 0.5f};
    float posicion[2] = {0.f, 0.f};
    float tamano[2] = {160.f, 40.f};
};

struct ImagenUI {
    float color[4] = {1.f, 1.f, 1.f, 1.f};
    std::string rutaTextura;
    // Si tapa el raton a los elementos de debajo.
    bool bloqueaRaton = true;
};

struct PanelUI {
    float color[4] = {0.f, 0.f, 0.f, 0.6f};
    bool bloqueaRaton = true;
};

struct TextoUI {
    std::string texto = "Texto";
    float tamanoFuente = 24.f;
    float color[4] = {1.f, 1.f, 1.f, 1.f};
    // 0 izquierda, 1 centro, 2 derecha.
    std::uint8_t alineacion = 1;
    bool ajustarLinea = false;
};

struct BotonUI {
    bool interactivo = true;
    float colorNormal[4] = {0.22f, 0.24f, 0.28f, 1.f};
    float colorSobre[4] = {0.30f, 0.33f, 0.38f, 1.f};
    float colorPulsado[4] = {0.16f, 0.17f, 0.20f, 1.f};
};

// ---- Efecto de pantalla ----
//
// Un shader de postproceso del proyecto (.frag/.glsl) aplicado a la imagen de
// la escena. Igual que el Canvas: el bloque lleva marca, version y largo.

// Un uniform del shader con el valor que le dio el usuario.
struct ParametroEfecto {
    enum Tipo : std::uint8_t { Flotante = 0, Vec2 = 1, Vec3 = 2, Vec4 = 3, ColorRGBA = 4, Textura = 5 };
    std::string nombre;
    std::uint8_t tipo = Flotante;
    // Componentes usados segun el tipo (1 a 4); el resto queda en 0.
    float valor[4] = {0.f, 0.f, 0.f, 0.f};
    // Tipo Textura: ruta relativa a la raiz de assets.
    std::string ruta;
};

struct EfectoPantalla {
    // 0 Camara: fijo en camara, se aplica siempre que esa camara dibuja.
    // 1 Zona: fijo en una zona del mundo, se aplica con la camara adentro.
    enum Modo : std::uint8_t { Camara = 0, Zona = 1 };
    enum Forma : std::uint8_t { Caja = 0, Esfera = 1 };
    // Shader del proyecto, relativo a la raiz de assets.
    std::string shader;
    std::uint8_t modo = Camara;
    // Modo Camara: nombre del objeto con la camara (vacio: la del propio
    // objeto o, si no tiene, la camara activa del juego).
    std::string camara;
    // Modo Zona: forma con el Transform del objeto. Caja: medidas en x, y, z;
    // esfera: tamano[0] es el radio.
    std::uint8_t forma = Caja;
    float tamano[3] = {10.f, 10.f, 10.f};
    // Distancia hacia adentro del borde en la que la intensidad sube de 0 a 1.
    float distanciaMezcla = 2.f;
    // Zonas superpuestas: la de mayor prioridad pesa mas.
    std::int32_t prioridad = 0;
    // Posicion en la cadena de efectos: el menor se aplica primero.
    std::int32_t orden = 0;
    float intensidad = 1.f;
    // Segundos de fundido al activarse y al desactivarse.
    float fundidoEntrada = 0.f;
    float fundidoSalida = 0.f;
    // Si el visor del editor lo muestra fuera de Play (en Play siempre).
    bool previsualizarEnEditor = true;
    std::vector<ParametroEfecto> parametros;
};

using DatosComponente =
    std::variant<Transform, Color, Model, Material, SpriteRenderer, CameraComponent, Light,
                 AudioSource, RigidBody, CubeCollider, EsfereCollider, Script,
                 PropiedadesEscena, Canvas, RectTransformUI, ImagenUI, PanelUI, TextoUI,
                 BotonUI, EfectoPantalla>;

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
// Nombres de todos los componentes que registra el motor v0.6.39 (los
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
