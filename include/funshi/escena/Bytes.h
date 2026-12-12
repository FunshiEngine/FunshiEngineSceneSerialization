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
#ifndef FUNSHI_ESCENA_BYTES_H
#define FUNSHI_ESCENA_BYTES_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace funshi::escena {

// Bytes en memoria. Todo el formato es little-endian con los tamanos del
// motor en x64: bool = 1 byte, int = 4 bytes y size_t = 8 bytes. La
// biblioteca los escribe con tamano fijo, asi un build de 32 bits o big-endian
// produce los mismos archivos que el motor.
using Bytes = std::vector<std::uint8_t>;

// Escritor secuencial sobre un buffer en memoria.
class Escritor {
public:
    void u8(std::uint8_t v) { datos_.push_back(v); }
    void booleano(bool v) { u8(v ? 1u : 0u); }
    void u32(std::uint32_t v);
    void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
    void u64(std::uint64_t v);
    void f32(float v);
    void f64(double v);
    void f32s(const float* v, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) f32(v[i]);
    }
    void crudo(const void* datos, std::size_t n);
    void crudo(const Bytes& datos) { crudo(datos.data(), datos.size()); }
    // Cadena con prefijo de largo de 4 bytes (rutas de Material/Sprite, valores
    // de SerializeField, tag del objeto).
    void cadena32(const std::string& s);
    // Cadena con prefijo de largo de 8 bytes (size_t del motor: nombres de
    // componente, rutas de Model/AudioSource/Script).
    void cadena64(const std::string& s);

    const Bytes& datos() const noexcept { return datos_; }
    Bytes&& tomar() noexcept { return std::move(datos_); }
    std::size_t tamano() const noexcept { return datos_.size(); }

private:
    Bytes datos_;
};

// Lector secuencial con limites: nunca lee fuera del buffer. Al primer dato
// invalido queda en error y las lecturas siguientes devuelven ceros.
class Lector {
public:
    Lector(const std::uint8_t* datos, std::size_t tamano) noexcept
        : datos_(datos), tamano_(tamano) {}
    explicit Lector(const Bytes& datos) noexcept
        : Lector(datos.data(), datos.size()) {}

    std::uint8_t u8();
    bool booleano() { return u8() != 0; }
    std::uint32_t u32();
    std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
    std::uint64_t u64();
    float f32();
    double f64();
    void f32s(float* destino, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) destino[i] = f32();
    }
    bool crudo(void* destino, std::size_t n);
    Bytes bytes(std::size_t n);
    // Cadenas con prefijo de largo; `maximo` acota el largo para no reservar
    // memoria absurda con un archivo corrupto.
    std::string cadena32(std::size_t maximo);
    std::string cadena64(std::size_t maximo);

    // Mira los proximos 4 bytes sin avanzar. False si no hay 4 bytes.
    bool espiar32(std::uint32_t& valor) const noexcept;
    bool espiar(void* destino, std::size_t n) const noexcept;

    std::size_t posicion() const noexcept { return pos_; }
    void irA(std::size_t pos) noexcept { pos_ = pos <= tamano_ ? pos : tamano_; }
    std::size_t restante() const noexcept { return tamano_ - pos_; }
    bool fin() const noexcept { return pos_ >= tamano_; }
    std::size_t tamano() const noexcept { return tamano_; }
    const std::uint8_t* datos() const noexcept { return datos_; }

    bool ok() const noexcept { return error_.empty(); }
    const std::string& error() const noexcept { return error_; }
    void fallar(const std::string& mensaje);

private:
    bool hay(std::size_t n);

    const std::uint8_t* datos_;
    std::size_t tamano_;
    std::size_t pos_ = 0;
    std::string error_;
};

// Limites de lectura, iguales a los de LimitesSerializacion del motor.
namespace limites {
constexpr std::size_t kRuta = 4096;
constexpr std::size_t kNombre = 256;
constexpr std::size_t kTexto = 1u << 20;
constexpr std::size_t kCantidad = 100000;
constexpr std::size_t kProfundidad = 32;
constexpr std::size_t kTag = 1024;
}  // namespace limites

// Lectura y escritura de archivos completos.
bool leerArchivo(const std::string& ruta, Bytes& destino, std::string* error = nullptr);
// Escribe en `ruta` pasando por un archivo temporal en la misma carpeta y un
// rename, para que un lector concurrente (el editor) nunca vea un archivo a
// medio escribir.
bool escribirArchivoAtomico(const std::string& ruta, const Bytes& datos,
                            std::string* error = nullptr);
bool escribirArchivoAtomico(const std::string& ruta, const std::string& texto,
                            std::string* error = nullptr);

}  // namespace funshi::escena

#endif
