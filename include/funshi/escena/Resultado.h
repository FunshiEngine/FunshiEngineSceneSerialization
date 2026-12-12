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
#ifndef FUNSHI_ESCENA_RESULTADO_H
#define FUNSHI_ESCENA_RESULTADO_H

#include <optional>
#include <string>
#include <utility>

namespace funshi::escena {

// Resultado de una operacion que puede fallar. La biblioteca no lanza
// excepciones por datos invalidos: un archivo corrupto vuelve como error con
// un mensaje que dice que archivo, que objeto y en que byte.
template <class T>
class Resultado {
public:
    Resultado(T valor) : valor_(std::move(valor)) {}  // NOLINT(google-explicit-constructor)

    static Resultado fallo(std::string mensaje) {
        Resultado r;
        r.error_ = std::move(mensaje);
        return r;
    }

    bool ok() const noexcept { return valor_.has_value(); }
    explicit operator bool() const noexcept { return ok(); }

    T& valor() & { return *valor_; }
    const T& valor() const& { return *valor_; }
    T&& valor() && { return std::move(*valor_); }
    T* operator->() { return &*valor_; }
    const T* operator->() const { return &*valor_; }
    T& operator*() & { return *valor_; }
    const T& operator*() const& { return *valor_; }

    const std::string& error() const noexcept { return error_; }

private:
    Resultado() = default;
    std::optional<T> valor_;
    std::string error_;
};

// Resultado sin valor.
class Estado {
public:
    Estado() = default;
    static Estado correcto() { return Estado(); }
    static Estado fallo(std::string mensaje) {
        Estado e;
        e.ok_ = false;
        e.error_ = std::move(mensaje);
        return e;
    }

    bool ok() const noexcept { return ok_; }
    explicit operator bool() const noexcept { return ok_; }
    const std::string& error() const noexcept { return error_; }

private:
    bool ok_ = true;
    std::string error_;
};

}  // namespace funshi::escena

#endif
