#ifndef CREDITO_H
#define CREDITO_H

#include <string>
#include "json.hpp"

using namespace std;
using json = nlohmann::ordered_json;

struct Credito {
    int id;
    string cliente;
    string telefono;     // <--- Nuevo campo para contacto
    double monto_solicitado;
    double tasa_interes;
    int plazo_meses;
    string estado;
    string comentario;   // <--- Nuevo campo para observaciones amplias

    // De Objeto C++ a JSON
    friend void to_json(json& j, const Credito& c) {
        j = json{
            {"id", c.id},
            {"cliente", c.cliente},
            {"telefono", c.telefono},
            {"monto_solicitado", c.monto_solicitado},
            {"tasa_interes", c.tasa_interes},
            {"plazo_meses", c.plazo_meses},
            {"estado", c.estado},
            {"comentario", c.comentario}
        };
    }

    // De JSON a Objeto C++
    friend void from_json(const json& j, Credito& c) {
        if (j.contains("id")) j.at("id").get_to(c.id);
        if (j.contains("cliente")) j.at("cliente").get_to(c.cliente);
        if (j.contains("telefono")) j.at("telefono").get_to(c.telefono);
        if (j.contains("monto_solicitado")) j.at("monto_solicitado").get_to(c.monto_solicitado);
        if (j.contains("tasa_interes")) j.at("tasa_interes").get_to(c.tasa_interes);
        if (j.contains("plazo_meses")) j.at("plazo_meses").get_to(c.plazo_meses);
        if (j.contains("estado")) j.at("estado").get_to(c.estado);
        if (j.contains("comentario")) j.at("comentario").get_to(c.comentario);
    }
};

#endif // CREDITO_H