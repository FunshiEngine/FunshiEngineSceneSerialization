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
#include "Ayuda.h"
#include "Prueba.h"

using namespace funshi::escena;

PRUEBA(bytes_little_endian) {
    Escritor out;
    out.u32(0x01020304u);
    out.u64(0x0102030405060708ull);
    out.f32(1.0f);
    const Bytes b = out.tomar();
    VERIFICAR_IGUAL(b.size(), 16u);
    VERIFICAR_IGUAL(int(b[0]), 4);
    VERIFICAR_IGUAL(int(b[3]), 1);
    VERIFICAR_IGUAL(int(b[4]), 8);
    VERIFICAR_IGUAL(int(b[11]), 1);
    // 1.0f = 0x3F800000
    VERIFICAR_IGUAL(int(b[14]), 0x80);
    VERIFICAR_IGUAL(int(b[15]), 0x3F);
}

PRUEBA(bytes_lector_detecta_fin) {
    Bytes b = {1, 2, 3};
    Lector in(b);
    in.u32();
    VERIFICAR(!in.ok());
    // Una vez con error, sigue con error y devuelve ceros.
    VERIFICAR_IGUAL(int(in.u8()), 0);
    VERIFICAR(!in.ok());
}

PRUEBA(bytes_cadena_con_limite) {
    Escritor out;
    out.cadena64(std::string(300, 'x'));
    const Bytes b = out.tomar();
    Lector in(b);
    in.cadena64(256);
    VERIFICAR(!in.ok());
    Lector otro(b);
    VERIFICAR_IGUAL(otro.cadena64(4096).size(), 300u);
    VERIFICAR(otro.fin());
}

PRUEBA(bytes_largo_enorme_no_reserva) {
    // Un largo de 2^63 no debe intentar reservar memoria.
    Escritor out;
    out.u64(0x8000000000000000ull);
    const Bytes b = out.tomar();
    Lector in(b);
    in.cadena64(SIZE_MAX);
    VERIFICAR(!in.ok());
}

PRUEBA(bytes_archivo_atomico) {
    ayuda::CarpetaTemporal dir;
    const std::string ruta = (dir.ruta() / "a.bin").u8string();
    VERIFICAR(escribirArchivoAtomico(ruta, Bytes{1, 2, 3}));
    VERIFICAR(escribirArchivoAtomico(ruta, Bytes{4, 5}));
    Bytes leido;
    VERIFICAR(leerArchivo(ruta, leido));
    VERIFICAR(leido == (Bytes{4, 5}));
    // No quedan temporales.
    int archivos = 0;
    for (const auto& e : std::filesystem::directory_iterator(dir.ruta())) {
        (void)e;
        ++archivos;
    }
    VERIFICAR_IGUAL(archivos, 1);
}
