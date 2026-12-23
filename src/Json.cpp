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
#include "funshi/escena/Json.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <functional>
#include <limits>
#include <set>
#include <type_traits>

namespace funshi::escena {

using nlohmann::json;

namespace {

// Decimal mas corto que vuelve al mismo float.
json numeroJson(float f) {
    if (!std::isfinite(f)) return json(static_cast<double>(f));
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof(buf), f);
    if (r.ec != std::errc()) return json(static_cast<double>(f));
    *r.ptr = '\0';
    return json(std::strtod(buf, nullptr));
}

bool esNumero(const json& j) { return j.is_number(); }

// Recorre los campos de un componente en uno de tres modos: escribirlos en un
// JSON, leer los que trae un JSON (cambio parcial) o describir su forma.
class Campos {
public:
    enum class Modo { Escribir, Leer, Esquema };

    Campos(Modo modo, json& salida, const json* entrada = nullptr)
        : modo_(modo), salida_(salida), entrada_(entrada) {}

    bool ok() const { return error_.empty(); }
    const std::string& error() const { return error_; }
    // Claves del JSON de entrada que ningun campo reconocio.
    std::vector<std::string> sobrantes() const {
        std::vector<std::string> salida;
        if (entrada_ && entrada_->is_object())
            for (const auto& [clave, valor] : entrada_->items())
                if (!vistas_.count(clave)) salida.push_back(clave);
        return salida;
    }

    void numero(const char* clave, float& v) {
        campo(clave, "number", [&](json& j) { j = numeroJson(v); },
              [&](const json& j) {
                  if (!esNumero(j)) return false;
                  v = static_cast<float>(j.get<double>());
                  return true;
              });
    }

    void entero(const char* clave, std::int32_t& v) {
        campo(clave, "integer", [&](json& j) { j = v; },
              [&](const json& j) {
                  if (!j.is_number_integer()) return false;
                  const auto x = j.get<std::int64_t>();
                  if (x < INT32_MIN || x > INT32_MAX) return false;
                  v = static_cast<std::int32_t>(x);
                  return true;
              });
    }

    // Entero chico acotado a [0, maximo].
    void enteroChico(const char* clave, std::uint8_t& v, std::uint8_t maximo) {
        campo(clave, "integer 0.." + std::to_string(maximo), [&](json& j) { j = v; },
              [&](const json& j) {
                  if (!j.is_number_integer()) return false;
                  const auto x = j.get<std::int64_t>();
                  if (x < 0 || x > maximo) return false;
                  v = static_cast<std::uint8_t>(x);
                  return true;
              });
    }

    void numeros(const char* clave, float* v, std::size_t n) {
        campo(clave, "number[" + std::to_string(n) + "]",
              [&](json& j) {
                  j = json::array();
                  for (std::size_t i = 0; i < n; ++i) j.push_back(numeroJson(v[i]));
              },
              [&](const json& j) {
                  if (!j.is_array() || j.size() != n) return false;
                  for (const json& x : j)
                      if (!esNumero(x)) return false;
                  for (std::size_t i = 0; i < n; ++i) v[i] = static_cast<float>(j[i].get<double>());
                  return true;
              });
    }

    void booleano(const char* clave, bool& v) {
        campo(clave, "bool", [&](json& j) { j = v; },
              [&](const json& j) {
                  if (!j.is_boolean()) return false;
                  v = j.get<bool>();
                  return true;
              });
    }

    void booleanos(const char* clave, bool* v, std::size_t n) {
        campo(clave, "bool[" + std::to_string(n) + "]",
              [&](json& j) {
                  j = json::array();
                  for (std::size_t i = 0; i < n; ++i) j.push_back(v[i]);
              },
              [&](const json& j) {
                  if (!j.is_array() || j.size() != n) return false;
                  for (const json& x : j)
                      if (!x.is_boolean()) return false;
                  for (std::size_t i = 0; i < n; ++i) v[i] = j[i].get<bool>();
                  return true;
              });
    }

    void texto(const char* clave, std::string& v) {
        campo(clave, "string", [&](json& j) { j = v; },
              [&](const json& j) {
                  if (!j.is_string()) return false;
                  v = j.get<std::string>();
                  return true;
              });
    }

    // Entero guardado como uno de varios nombres ("perspective", ...).
    void enumerado(const char* clave, std::int32_t& v, const std::vector<const char*>& nombres) {
        std::string forma;
        for (const char* n : nombres) forma += (forma.empty() ? "" : "|") + std::string(n);
        campo(clave, forma,
              [&](json& j) {
                  if (v >= 0 && static_cast<std::size_t>(v) < nombres.size())
                      j = nombres[static_cast<std::size_t>(v)];
                  else
                      j = v;
              },
              [&](const json& j) {
                  if (!j.is_string()) return false;
                  for (std::size_t i = 0; i < nombres.size(); ++i)
                      if (j.get<std::string>() == nombres[i]) {
                          v = static_cast<std::int32_t>(i);
                          return true;
                      }
                  return false;
              });
    }

    // Objeto anidado (el desplazamiento de un collider).
    void anidado(const char* clave, const std::function<void(Campos&)>& visitar) {
        vistas_.insert(clave);
        if (!ok()) return;
        if (modo_ == Modo::Leer) {
            if (!entrada_ || !entrada_->contains(clave)) return;
            const json& sub = (*entrada_)[clave];
            if (!sub.is_object()) {
                error_ = "'" + std::string(clave) + "' debe ser un objeto";
                return;
            }
            json basura;
            Campos c(Modo::Leer, basura, &sub);
            visitar(c);
            if (!c.ok()) {
                error_ = std::string(clave) + "." + c.error();
                return;
            }
            const auto sobra = c.sobrantes();
            if (!sobra.empty()) error_ = "clave desconocida '" + std::string(clave) + "." + sobra[0] + "'";
            return;
        }
        json sub = json::object();
        Campos c(modo_, sub);
        visitar(c);
        salida_[clave] = std::move(sub);
    }

    // Campo con forma propia (los valores de un Script).
    void libre(const char* clave, const std::string& forma, const std::function<void(json&)>& escribir,
               const std::function<std::string(const json&)>& leer) {
        vistas_.insert(clave);
        if (!ok()) return;
        if (modo_ == Modo::Escribir) {
            escribir(salida_[clave]);
        } else if (modo_ == Modo::Esquema) {
            salida_[clave] = forma;
        } else if (entrada_ && entrada_->contains(clave)) {
            const std::string e = leer((*entrada_)[clave]);
            if (!e.empty()) error_ = "'" + std::string(clave) + "': " + e;
        }
    }

private:
    void campo(const char* clave, const std::string& forma, const std::function<void(json&)>& escribir,
               const std::function<bool(const json&)>& leer) {
        vistas_.insert(clave);
        if (!ok()) return;
        switch (modo_) {
            case Modo::Escribir: escribir(salida_[clave]); break;
            case Modo::Esquema: salida_[clave] = forma; break;
            case Modo::Leer:
                if (entrada_ && entrada_->contains(clave) && !leer((*entrada_)[clave]))
                    error_ = "'" + std::string(clave) + "' debe ser " + forma;
                break;
        }
    }

    Modo modo_;
    json& salida_;
    const json* entrada_;
    std::string error_;
    std::set<std::string> vistas_;
};

void visitar(Campos& c, Transform& t) {
    c.numeros("position", t.posicion, 3);
    c.numeros("rotation", t.rotacion, 4);  // {angulo, x, y, z}
    c.numeros("scale", t.escala, 3);
    c.booleano("freezeChildren", t.congelarHijos);
}

void visitar(Campos& c, Color& d) { c.numeros("color", d.rgb, 3); }

void visitar(Campos& c, Model& d) { c.texto("modelPath", d.ruta); }

void visitar(Campos& c, Material& d) {
    c.numeros("ambient", d.ambiente, 4);
    c.numeros("diffuse", d.difuso, 4);
    c.numeros("specular", d.especular, 4);
    c.numeros("emission", d.emision, 4);
    c.numero("shininess", d.brillo);
    c.texto("diffuseMap", d.mapaDifuso);
    c.texto("specularMap", d.mapaEspecular);
    c.texto("normalMap", d.mapaNormal);
    c.texto("emissionMap", d.mapaEmision);
    c.numeros("uvScale", d.uvEscala, 2);
    c.numeros("uvOffset", d.uvDesplazamiento, 2);
    c.booleano("doubleSided", d.dobleCara);
}

void visitar(Campos& c, SpriteRenderer& d) {
    c.texto("texture", d.textura);
    c.numeros("tint", d.tinte, 4);
    c.numeros("size", d.tamano, 2);
    c.numeros("uvRect", d.uvRect, 4);
    std::int32_t filtro = d.filtroCercano ? 1 : 0;
    c.enumerado("filter", filtro, {"linear", "nearest"});
    d.filtroCercano = filtro == 1;
}

void visitar(Campos& c, CameraComponent& d) {
    c.numero("fov", d.fov);
    c.numero("near", d.cerca);
    c.numero("far", d.lejos);
    c.numero("speed", d.velocidad);
    c.booleano("pintar", d.vistaPrevia);
    c.enumerado("projection", d.proyeccion, {"perspective", "orthographic"});
    c.numero("orthoSize", d.tamanoOrto);
}

void visitar(Campos& c, Light& d) {
    c.enumerado("lightType", d.tipo, {"directional", "point", "spot"});
    c.numeros("ambient", d.ambiente, 3);
    c.numeros("diffuse", d.difusa, 3);
    c.numeros("specular", d.especular, 3);
    float atenuacion[3] = {d.constante, d.lineal, d.cuadratica};
    c.numeros("attenuation", atenuacion, 3);  // {constante, lineal, cuadratica}
    d.constante = atenuacion[0];
    d.lineal = atenuacion[1];
    d.cuadratica = atenuacion[2];
    c.numero("cutOff", d.anguloCono);
}

void visitar(Campos& c, AudioSource& d) {
    c.texto("clip", d.clip);
    c.numero("volume", d.volumen);
    c.booleano("loop", d.repetir);
    c.booleano("autoplay", d.autoReproducir);
    c.booleano("spatial", d.espacial);
}

void visitar(Campos& c, RigidBody& d) {
    c.booleano("active", d.activo);
    c.numero("mass", d.masa);
    c.numeros("position", d.posicion, 3);
    c.numeros("rotation", d.rotacion, 4);  // cuaternion x, y, z, w
    c.booleano("useGravity", d.usarGravedad);
    c.numero("gravityScale", d.escalaGravedad);
    c.numero("friction", d.friccion);
    c.booleanos("freezePosition", d.congelarPosicion, 3);
    c.booleanos("freezeRotation", d.congelarRotacion, 3);
    c.booleano("sensor", d.sensor);
    c.enteroChico("layer", d.capa, 31);
    c.enteroChico("ccd", d.ccd, 2);  // 0 apagado, 1 siempre, 2 automatico
    c.booleano("canSleep", d.puedeDormir);
}

void visitarCollider(Campos& c, Collider& d) {
    c.booleano("visible", d.visible);
    c.numero("radius", d.radio);
    c.anidado("offset", [&d](Campos& sub) { visitar(sub, d.desplazamiento); });
}

void visitar(Campos& c, CubeCollider& d) {
    visitarCollider(c, d.base);
    c.numeros("halfExtents", d.semiEjes, 3);
}

void visitar(Campos& c, EsfereCollider& d) { visitarCollider(c, d.base); }

void visitar(Campos& c, PropiedadesEscena& d) {
    c.numeros("ambientLight", d.luzAmbiente, 3);
    c.booleano("fogEnabled", d.nieblaActiva);
    c.numeros("fogColor", d.nieblaColor, 3);
    c.numero("fogStart", d.nieblaInicio);
    c.numero("fogEnd", d.nieblaFin);
    c.numeros("gravity", d.gravedad, 3);
    c.booleano("ownBackground2D", d.fondo2DPropio);
    c.numeros("background2D", d.fondo2D, 3);
}

// Enumerado guardado en un byte.
void enumeradoByte(Campos& c, const char* clave, std::uint8_t& v,
                   const std::vector<const char*>& nombres) {
    std::int32_t x = v;
    c.enumerado(clave, x, nombres);
    v = static_cast<std::uint8_t>(x);
}

void visitar(Campos& c, Canvas& d) {
    enumeradoByte(c, "renderMode", d.modo, {"screen", "camera", "world"});
    c.entero("sortOrder", d.orden);
    enumeradoByte(c, "scaleMode", d.modoEscalado, {"constantPixels", "scaleWithScreen"});
    c.numeros("referenceResolution", d.referencia, 2);
    c.numero("match", d.mezcla);
    c.numero("scaleFactor", d.factorFijo);
    c.texto("camera", d.camara);
    c.numero("planeDistance", d.distancia);
    c.numero("pixelsPerUnit", d.pixelesPorUnidad);
}

void visitar(Campos& c, RectTransformUI& d) {
    c.numeros("anchorMin", d.anclaMin, 2);
    c.numeros("anchorMax", d.anclaMax, 2);
    c.numeros("pivot", d.pivote, 2);
    c.numeros("position", d.posicion, 2);
    c.numeros("size", d.tamano, 2);
}

void visitar(Campos& c, ImagenUI& d) {
    c.numeros("color", d.color, 4);
    c.texto("texture", d.rutaTextura);
    c.booleano("blocksPointer", d.bloqueaRaton);
}

void visitar(Campos& c, PanelUI& d) {
    c.numeros("color", d.color, 4);
    c.booleano("blocksPointer", d.bloqueaRaton);
}

void visitar(Campos& c, TextoUI& d) {
    c.texto("text", d.texto);
    c.numero("fontSize", d.tamanoFuente);
    c.numeros("color", d.color, 4);
    enumeradoByte(c, "alignment", d.alineacion, {"left", "center", "right"});
    c.booleano("wrap", d.ajustarLinea);
}

void visitar(Campos& c, BotonUI& d) {
    c.booleano("interactable", d.interactivo);
    c.numeros("normalColor", d.colorNormal, 4);
    c.numeros("hoverColor", d.colorSobre, 4);
    c.numeros("pressedColor", d.colorPulsado, 4);
}

// ---- Efecto de pantalla ----------------------------------------------------

const std::vector<const char*>& nombresTipoParametro() {
    static const std::vector<const char*> nombres = {"float", "vec2", "vec3", "vec4", "color",
                                                     "texture"};
    return nombres;
}

// Cantidad de componentes de valor que usa cada tipo (la textura usa la ruta).
std::size_t componentesTipoParametro(std::uint8_t tipo) {
    switch (tipo) {
        case ParametroEfecto::Flotante: return 1;
        case ParametroEfecto::Vec2: return 2;
        case ParametroEfecto::Vec3: return 3;
        case ParametroEfecto::Vec4:
        case ParametroEfecto::ColorRGBA: return 4;
        default: return 0;
    }
}

json parametrosEfectoAJson(const std::vector<ParametroEfecto>& parametros) {
    json lista = json::array();
    for (const ParametroEfecto& p : parametros) {
        json j;
        j["name"] = p.nombre;
        const auto& nombres = nombresTipoParametro();
        if (p.tipo < nombres.size()) j["type"] = nombres[p.tipo];
        else j["type"] = p.tipo;
        const std::size_t n = componentesTipoParametro(p.tipo);
        if (p.tipo == ParametroEfecto::Textura) {
            j["path"] = p.ruta;
        } else if (n == 1) {
            j["value"] = numeroJson(p.valor[0]);
        } else {
            j["value"] = json::array();
            for (std::size_t i = 0; i < n; ++i) j["value"].push_back(numeroJson(p.valor[i]));
        }
        lista.push_back(std::move(j));
    }
    return lista;
}

std::string jsonAParametrosEfecto(const json& j, std::vector<ParametroEfecto>& salida) {
    if (!j.is_array()) return "parameters debe ser una lista";
    if (j.size() > 64) return "parameters admite hasta 64 elementos";
    std::vector<ParametroEfecto> leidos;
    for (const json& x : j) {
        if (!x.is_object()) return "cada parametro es un objeto {name, type, value|path}";
        ParametroEfecto p;
        if (!x.contains("name") || !x["name"].is_string() || x["name"].get<std::string>().empty())
            return "parametro sin name";
        p.nombre = x["name"].get<std::string>();
        if (!x.contains("type") || !x["type"].is_string()) return "parametro sin type";
        const std::string tipo = x["type"].get<std::string>();
        const auto& nombres = nombresTipoParametro();
        bool conocido = false;
        for (std::size_t i = 0; i < nombres.size(); ++i)
            if (tipo == nombres[i]) {
                p.tipo = static_cast<std::uint8_t>(i);
                conocido = true;
            }
        if (!conocido) return "type de parametro desconocido: " + tipo;
        const std::size_t n = componentesTipoParametro(p.tipo);
        if (p.tipo == ParametroEfecto::Textura) {
            if (!x.contains("path") || !x["path"].is_string()) return "parametro texture sin path";
            p.ruta = x["path"].get<std::string>();
        } else if (n == 1) {
            if (!x.contains("value") || !esNumero(x["value"])) return "parametro float sin value numerico";
            p.valor[0] = static_cast<float>(x["value"].get<double>());
        } else {
            const json* v = x.contains("value") ? &x["value"] : nullptr;
            if (!v || !v->is_array() || v->size() != n)
                return "parametro " + tipo + " necesita value con " + std::to_string(n) + " numeros";
            for (std::size_t i = 0; i < n; ++i) {
                if (!esNumero((*v)[i])) return "value de " + p.nombre + " con un elemento no numerico";
                p.valor[i] = static_cast<float>((*v)[i].get<double>());
            }
        }
        leidos.push_back(std::move(p));
    }
    salida = std::move(leidos);
    return "";
}

void visitar(Campos& c, EfectoPantalla& d) {
    c.texto("shader", d.shader);
    enumeradoByte(c, "mode", d.modo, {"camera", "zone"});
    c.texto("camera", d.camara);
    enumeradoByte(c, "shape", d.forma, {"box", "sphere"});
    c.numeros("size", d.tamano, 3);
    c.numero("blendDistance", d.distanciaMezcla);
    c.entero("priority", d.prioridad);
    c.entero("order", d.orden);
    c.numero("intensity", d.intensidad);
    c.numero("fadeIn", d.fundidoEntrada);
    c.numero("fadeOut", d.fundidoSalida);
    c.booleano("previewInEditor", d.previsualizarEnEditor);
    c.libre(
        "parameters", "[{name, type: float|vec2|vec3|vec4|color|texture, value|path}]",
        [&d](json& j) { j = parametrosEfectoAJson(d.parametros); },
        [&d](const json& j) { return jsonAParametrosEfecto(j, d.parametros); });
}

// ---- Valores SerializeField de un Script ---------------------------------

json valoresAJson(const std::vector<ValorCampo>& valores);

json valorAJson(const ValorCampo& v) {
    json j;
    j["name"] = v.nombre;
    j["type"] = nombreTagCampo(v.tag);
    json& valor = j["value"];
    switch (v.tag) {
        case TagCampo::Entero: valor = v.entero; break;
        case TagCampo::Flotante: valor = numeroJson(v.flotante); break;
        case TagCampo::Doble: valor = v.doble; break;
        case TagCampo::Booleano: valor = v.booleano; break;
        case TagCampo::Texto:
        case TagCampo::Objeto:
        case TagCampo::Componente: valor = v.texto; break;
        case TagCampo::Vec3: valor = {numeroJson(v.vec3[0]), numeroJson(v.vec3[1]), numeroJson(v.vec3[2])}; break;
        case TagCampo::Enteros: valor = v.enteros; break;
        case TagCampo::Flotantes:
            valor = json::array();
            for (float f : v.flotantes) valor.push_back(numeroJson(f));
            break;
        case TagCampo::Dobles: valor = v.dobles; break;
        case TagCampo::Booleanos:
            valor = json::array();
            for (bool b : v.booleanos) valor.push_back(b);
            break;
        case TagCampo::Textos:
        case TagCampo::Objetos: valor = v.textos; break;
        case TagCampo::Vec3s:
            valor = json::array();
            for (const Vec3& x : v.vec3s) valor.push_back({numeroJson(x[0]), numeroJson(x[1]), numeroJson(x[2])});
            break;
        case TagCampo::Grupo: valor = valoresAJson(v.grupo); break;
        case TagCampo::Grupos:
            valor = json::array();
            for (const auto& g : v.grupos) valor.push_back(valoresAJson(g));
            break;
    }
    return j;
}

json valoresAJson(const std::vector<ValorCampo>& valores) {
    json salida = json::array();
    for (const ValorCampo& v : valores) salida.push_back(valorAJson(v));
    return salida;
}

std::string jsonAValores(const json& j, std::vector<ValorCampo>& salida, std::size_t profundidad);

bool vec3Json(const json& j, Vec3& v) {
    if (!j.is_array() || j.size() != 3) return false;
    for (std::size_t i = 0; i < 3; ++i) {
        if (!j[i].is_number()) return false;
        v[i] = static_cast<float>(j[i].get<double>());
    }
    return true;
}

template <class T, class Es, class Toma>
bool lista(const json& j, std::vector<T>& salida, Es es, Toma toma) {
    if (!j.is_array()) return false;
    salida.clear();
    for (const json& x : j) {
        if (!es(x)) return false;
        salida.push_back(toma(x));
    }
    return true;
}

std::string jsonAValor(const json& j, ValorCampo& v, std::size_t profundidad) {
    if (!j.is_object()) return "cada campo debe ser un objeto {name, type, value}";
    if (!j.contains("name") || !j["name"].is_string()) return "falta 'name'";
    if (!j.contains("type") || !j["type"].is_string()) return "falta 'type'";
    v.nombre = j["name"].get<std::string>();
    if (!tagCampoDesdeNombre(j["type"].get<std::string>(), v.tag))
        return "tipo de campo desconocido '" + j["type"].get<std::string>() + "'";
    if (!j.contains("value")) return "falta 'value' en '" + v.nombre + "'";
    const json& x = j["value"];
    const std::string error = "valor invalido para '" + v.nombre + "' (" + nombreTagCampo(v.tag) + ")";
    auto numero = [](const json& n) { return n.is_number(); };
    switch (v.tag) {
        case TagCampo::Entero:
            if (!x.is_number_integer()) return error;
            v.entero = x.get<std::int32_t>();
            return {};
        case TagCampo::Flotante:
            if (!x.is_number()) return error;
            v.flotante = static_cast<float>(x.get<double>());
            return {};
        case TagCampo::Doble:
            if (!x.is_number()) return error;
            v.doble = x.get<double>();
            return {};
        case TagCampo::Booleano:
            if (!x.is_boolean()) return error;
            v.booleano = x.get<bool>();
            return {};
        case TagCampo::Texto:
        case TagCampo::Objeto:
        case TagCampo::Componente:
            if (!x.is_string()) return error;
            v.texto = x.get<std::string>();
            return {};
        case TagCampo::Vec3: return vec3Json(x, v.vec3) ? std::string() : error;
        case TagCampo::Enteros:
            return lista(x, v.enteros, [](const json& n) { return n.is_number_integer(); },
                         [](const json& n) { return n.get<std::int32_t>(); })
                       ? std::string()
                       : error;
        case TagCampo::Flotantes:
            return lista(x, v.flotantes, numero,
                         [](const json& n) { return static_cast<float>(n.get<double>()); })
                       ? std::string()
                       : error;
        case TagCampo::Dobles:
            return lista(x, v.dobles, numero, [](const json& n) { return n.get<double>(); }) ? std::string()
                                                                                              : error;
        case TagCampo::Booleanos:
            return lista(x, v.booleanos, [](const json& n) { return n.is_boolean(); },
                         [](const json& n) { return n.get<bool>(); })
                       ? std::string()
                       : error;
        case TagCampo::Textos:
        case TagCampo::Objetos:
            return lista(x, v.textos, [](const json& n) { return n.is_string(); },
                         [](const json& n) { return n.get<std::string>(); })
                       ? std::string()
                       : error;
        case TagCampo::Vec3s: {
            if (!x.is_array()) return error;
            v.vec3s.clear();
            for (const json& e : x) {
                Vec3 p{};
                if (!vec3Json(e, p)) return error;
                v.vec3s.push_back(p);
            }
            return {};
        }
        case TagCampo::Grupo: return jsonAValores(x, v.grupo, profundidad + 1);
        case TagCampo::Grupos: {
            if (!x.is_array()) return error;
            v.grupos.clear();
            for (const json& g : x) {
                v.grupos.emplace_back();
                const std::string e = jsonAValores(g, v.grupos.back(), profundidad + 1);
                if (!e.empty()) return e;
            }
            return {};
        }
    }
    return error;
}

std::string jsonAValores(const json& j, std::vector<ValorCampo>& salida, std::size_t profundidad) {
    if (profundidad > limites::kProfundidad) return "campos demasiado anidados";
    if (!j.is_array()) return "debe ser una lista de campos {name, type, value}";
    std::vector<ValorCampo> valores;
    for (const json& x : j) {
        ValorCampo v;
        const std::string e = jsonAValor(x, v, profundidad);
        if (!e.empty()) return e;
        valores.push_back(std::move(v));
    }
    salida = std::move(valores);
    return {};
}

void visitar(Campos& c, Script& d) {
    c.texto("scriptPath", d.ruta);
    c.texto("className", d.clase);
    c.texto("componentName", d.nombreComponente);
    c.libre(
        "fields", "[{name, type, value}]", [&d](json& j) { j = valoresAJson(d.valores); },
        [&d](const json& j) {
            const std::string e = jsonAValores(j, d.valores, 0);
            // Con valores nuevos, los metadatos se vuelven a derivar al guardar.
            if (e.empty()) d.metadatos.clear();
            return e;
        });
}

void visitarDatos(Campos& c, DatosComponente& datos) {
    std::visit([&c](auto& d) { visitar(c, d); }, datos);
}

// Nombres viejos que acepta el CLI.
json normalizarClaves(const json& entrada, const DatosComponente& datos) {
    json salida = entrada;
    auto renombrar = [&salida](const char* viejo, const char* nuevo) {
        if (salida.contains(viejo) && !salida.contains(nuevo)) {
            salida[nuevo] = salida[viejo];
            salida.erase(viejo);
        }
    };
    if (std::holds_alternative<RigidBody>(datos)) renombrar("masa", "mass");
    if (std::holds_alternative<AudioSource>(datos)) renombrar("espacial", "spatial");
    if (std::holds_alternative<CubeCollider>(datos) || std::holds_alternative<EsfereCollider>(datos))
        renombrar("radio", "radius");
    return salida;
}

}  // namespace

json componenteAJson(const Componente& componente) {
    json salida = json::object();
    salida["type"] = componente.tipo();
    DatosComponente copia = componente.datos;
    Campos c(Campos::Modo::Escribir, salida);
    visitarDatos(c, copia);
    return salida;
}

json objetoAJson(const Objeto& objeto) {
    json salida;
    salida["id"] = objeto.id;
    salida["name"] = objeto.nombre();
    salida["tag"] = objeto.tag;
    salida["active"] = objeto.activo;
    salida["tam"] = objeto.tam;
    json componentes = json::array();
    for (const Componente& c : objeto.componentes) componentes.push_back(componenteAJson(c));
    salida["components"] = std::move(componentes);
    if (objeto.tieneOpacos())
        salida["unsupportedComponents"] = {{"count", objeto.cantidadOpacos},
                                           {"firstType", objeto.primerTipoOpaco}};
    return salida;
}

json nodoAJson(const NodoEscena& nodo, bool conHijos) {
    json salida;
    if (nodo.cargado()) {
        salida = objetoAJson(nodo.objeto);
    } else {
        salida["id"] = nodo.objeto.id;
        salida["loadError"] = nodo.errorCarga;
    }
    if (conHijos) {
        json hijos = json::array();
        for (const NodoEscena& h : nodo.hijos) hijos.push_back(nodoAJson(h, true));
        salida["children"] = std::move(hijos);
    }
    return salida;
}

json jerarquiaAJson(const NodoEscena& nodo) {
    json salida;
    salida["id"] = nodo.objeto.id;
    if (nodo.cargado())
        salida["name"] = nodo.objeto.nombre();
    else
        salida["loadError"] = nodo.errorCarga;
    json hijos = json::array();
    for (const NodoEscena& h : nodo.hijos) hijos.push_back(jerarquiaAJson(h));
    salida["children"] = std::move(hijos);
    return salida;
}

Estado aplicarJson(const json& cambios, DatosComponente& datos) {
    if (!cambios.is_object()) return Estado::fallo("los cambios deben ser un objeto JSON");
    json entrada = normalizarClaves(cambios, datos);
    entrada.erase("type");
    DatosComponente copia = datos;
    json basura;
    Campos c(Campos::Modo::Leer, basura, &entrada);
    visitarDatos(c, copia);
    if (!c.ok()) return Estado::fallo(c.error());
    const auto sobra = c.sobrantes();
    if (!sobra.empty())
        return Estado::fallo("clave desconocida '" + sobra[0] + "' para " + nombreTipoDe(datos));
    datos = std::move(copia);
    return Estado::correcto();
}

Resultado<DatosComponente> componenteDesdeJson(const json& j) {
    if (!j.is_object() || !j.contains("type") || !j["type"].is_string())
        return Resultado<DatosComponente>::fallo("falta \"type\" con el tipo de componente");
    DatosComponente datos;
    const std::string tipo = j["type"].get<std::string>();
    if (!componentePorDefecto(tipo, datos))
        return Resultado<DatosComponente>::fallo("tipo de componente no soportado: " + tipo);
    Estado estado = aplicarJson(j, datos);
    if (!estado.ok()) return Resultado<DatosComponente>::fallo(estado.error());
    return datos;
}

json esquemaComponente(const std::string& tipo) {
    DatosComponente datos;
    json salida = json::object();
    if (!componentePorDefecto(tipo, datos)) return salida;
    Campos c(Campos::Modo::Esquema, salida);
    visitarDatos(c, datos);
    return salida;
}

}  // namespace funshi::escena
