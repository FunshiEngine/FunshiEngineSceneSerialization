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
#include "funshi/escena/Bytes.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <system_error>

namespace funshi::escena {

void Escritor::u32(std::uint32_t v) {
    for (int i = 0; i < 4; ++i) datos_.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

void Escritor::u64(std::uint64_t v) {
    for (int i = 0; i < 8; ++i) datos_.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

void Escritor::f32(float v) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    u32(bits);
}

void Escritor::f64(double v) {
    std::uint64_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    u64(bits);
}

void Escritor::crudo(const void* datos, std::size_t n) {
    if (n == 0) return;
    const auto* p = static_cast<const std::uint8_t*>(datos);
    datos_.insert(datos_.end(), p, p + n);
}

void Escritor::cadena32(const std::string& s) {
    u32(static_cast<std::uint32_t>(s.size()));
    crudo(s.data(), s.size());
}

void Escritor::cadena64(const std::string& s) {
    u64(static_cast<std::uint64_t>(s.size()));
    crudo(s.data(), s.size());
}

void Lector::fallar(const std::string& mensaje) {
    if (error_.empty()) error_ = mensaje + " (byte " + std::to_string(pos_) + ")";
}

bool Lector::hay(std::size_t n) {
    if (!error_.empty()) return false;
    if (n > tamano_ - pos_) {
        fallar("archivo truncado: se esperaban " + std::to_string(n) + " bytes y quedan " +
               std::to_string(tamano_ - pos_));
        return false;
    }
    return true;
}

std::uint8_t Lector::u8() {
    if (!hay(1)) return 0;
    return datos_[pos_++];
}

std::uint32_t Lector::u32() {
    if (!hay(4)) return 0;
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(datos_[pos_ + i]) << (8 * i);
    pos_ += 4;
    return v;
}

std::uint64_t Lector::u64() {
    if (!hay(8)) return 0;
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= static_cast<std::uint64_t>(datos_[pos_ + i]) << (8 * i);
    pos_ += 8;
    return v;
}

float Lector::f32() {
    const std::uint32_t bits = u32();
    float v = 0.f;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

double Lector::f64() {
    const std::uint64_t bits = u64();
    double v = 0.0;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

bool Lector::crudo(void* destino, std::size_t n) {
    if (!hay(n)) {
        std::memset(destino, 0, n);
        return false;
    }
    if (n > 0) std::memcpy(destino, datos_ + pos_, n);
    pos_ += n;
    return true;
}

Bytes Lector::bytes(std::size_t n) {
    if (!hay(n)) return {};
    Bytes salida(datos_ + pos_, datos_ + pos_ + n);
    pos_ += n;
    return salida;
}

std::string Lector::cadena32(std::size_t maximo) {
    const std::uint32_t n = u32();
    if (!ok()) return {};
    if (n > maximo) {
        fallar("largo de texto invalido (" + std::to_string(n) + ")");
        return {};
    }
    if (!hay(n)) return {};
    std::string s(n, '\0');
    crudo(s.data(), n);
    return ok() ? s : std::string();
}

std::string Lector::cadena64(std::size_t maximo) {
    const std::uint64_t n = u64();
    if (!ok()) return {};
    if (n > maximo) {
        fallar("largo de texto invalido (" + std::to_string(n) + ")");
        return {};
    }
    if (n > restante()) {
        fallar("archivo truncado: se esperaban " + std::to_string(n) + " bytes y quedan " +
               std::to_string(restante()));
        return {};
    }
    std::string s(static_cast<std::size_t>(n), '\0');
    crudo(s.data(), static_cast<std::size_t>(n));
    return ok() ? s : std::string();
}

bool Lector::espiar32(std::uint32_t& valor) const noexcept {
    if (!error_.empty() || tamano_ - pos_ < 4) return false;
    valor = 0;
    for (int i = 0; i < 4; ++i) valor |= static_cast<std::uint32_t>(datos_[pos_ + i]) << (8 * i);
    return true;
}

bool Lector::espiar(void* destino, std::size_t n) const noexcept {
    if (!error_.empty() || tamano_ - pos_ < n) return false;
    std::memcpy(destino, datos_ + pos_, n);
    return true;
}

bool leerArchivo(const std::string& ruta, Bytes& destino, std::string* error) {
    std::ifstream in(std::filesystem::u8path(ruta), std::ios::binary);
    if (!in) {
        if (error) *error = "no se pudo abrir " + ruta;
        return false;
    }
    in.seekg(0, std::ios::end);
    const std::streamoff tamano = in.tellg();
    if (tamano < 0) {
        if (error) *error = "no se pudo leer " + ruta;
        return false;
    }
    in.seekg(0, std::ios::beg);
    destino.assign(static_cast<std::size_t>(tamano), 0);
    if (tamano > 0 && !in.read(reinterpret_cast<char*>(destino.data()), tamano)) {
        if (error) *error = "no se pudo leer " + ruta;
        return false;
    }
    return true;
}

namespace {

bool escribirAtomico(const std::string& ruta, const char* datos, std::size_t n,
                     std::ios::openmode modo, std::string* error) {
    namespace fs = std::filesystem;
    const fs::path destino = fs::u8path(ruta);
    std::random_device rd;
    const fs::path temporal =
        destino.parent_path() /
        ("." + destino.filename().string() + ".tmp" + std::to_string(rd() & 0xFFFFFF));
    {
        std::ofstream out(temporal, modo | std::ios::trunc);
        if (!out) {
            if (error) *error = "no se pudo escribir " + temporal.u8string();
            return false;
        }
        if (n > 0) out.write(datos, static_cast<std::streamsize>(n));
        out.flush();
        if (!out) {
            if (error) *error = "no se pudo escribir " + temporal.u8string();
            std::error_code ec;
            out.close();
            fs::remove(temporal, ec);
            return false;
        }
    }
    std::error_code ec;
    fs::rename(temporal, destino, ec);
    if (ec) {
        // En Windows rename falla si el destino esta abierto por otro proceso:
        // se intenta reemplazar a mano antes de rendirse.
        std::error_code ec2;
        fs::remove(destino, ec2);
        fs::rename(temporal, destino, ec);
    }
    if (ec) {
        if (error) *error = "no se pudo reemplazar " + ruta + ": " + ec.message();
        std::error_code ec3;
        fs::remove(temporal, ec3);
        return false;
    }
    return true;
}

}  // namespace

bool escribirArchivoAtomico(const std::string& ruta, const Bytes& datos, std::string* error) {
    return escribirAtomico(ruta, reinterpret_cast<const char*>(datos.data()), datos.size(),
                           std::ios::binary, error);
}

bool escribirArchivoAtomico(const std::string& ruta, const std::string& texto,
                            std::string* error) {
    // Modo texto, igual que el motor (en Windows "\n" se escribe como "\r\n").
    return escribirAtomico(ruta, texto.data(), texto.size(), std::ios::out, error);
}

}  // namespace funshi::escena
