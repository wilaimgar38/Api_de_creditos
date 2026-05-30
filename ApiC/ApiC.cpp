#include <iostream>
#include <vector>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <sstream>
#include "httplib.h"    // servidor HTTP (endpoints)
#include "json.hpp"     // formato JSON
#include "credito.h" 

using namespace std;
using namespace httplib;

// (lista) para almacenar los créditos
vector<Credito> creditos_db;

// Contador global para asignar ID
int proximo_id = 1;

// evita que dos hilos modifiquen la lista al mismo tiempo
mutex db_mutex;

// Archivo de texto local donde se guardan los datos persistentemente
const string archivo_datos = "creditos.dat";

// Guarda la lista de créditos en el archivo (asume que ya se tiene el lock del mutex)
void guardar_creditos_con_lock_adquirido() {
    json j_array = json::array();
    for (const auto& c : creditos_db) {
        j_array.push_back(c); // Convierte cada objeto Credito a formato JSON
    }

    ofstream archivo(archivo_datos); // Abre el archivo para escribir
    if (archivo.is_open()) {
        archivo << j_array.dump(4);  // Guarda el JSON con indentación de 4 espacios
        archivo.close();
    }
    else {
        cerr << "Error al abrir " << archivo_datos << " para escritura." << endl;
    }
}

// Carga los créditos guardados al iniciar el servidor
void cargar_creditos() {
    lock_guard<mutex> lock(db_mutex); // Bloquea la base de datos mientras lee el archivo

    ifstream archivo(archivo_datos); // Abre el archivo de lectura
    if (archivo.is_open()) {
        try {
            json j_array_leido;
            archivo >> j_array_leido; // Lee todo el contenido JSON
            if (j_array_leido.is_array()) {
                for (const auto& j_credito : j_array_leido) {
                    Credito c = j_credito.get<Credito>(); // Convierte JSON de vuelta a objeto Credito
                    creditos_db.push_back(c);
                    if (c.id >= proximo_id) {
                        proximo_id = c.id + 1; // Sincroniza el contador de IDs para evitar duplicados
                    }
                }
            }
            cout << "Cartera de creditos cargada desde " << archivo_datos << endl;
        }
        catch (json::parse_error& e) {
            cerr << "Error al parsear JSON de creditos: " << e.what() << endl;
        }
        catch (json::type_error& e) {
            cerr << "Error de tipo JSON de creditos: " << e.what() << endl;
        }
        archivo.close();
    }
    else {
        cout << "No se encontro " << archivo_datos << ". Iniciando cartera vacia." << endl;
    }

    // Doble verificación de seguridad para asegurar que proximo_id sea el correcto
    if (creditos_db.empty() && proximo_id < 1) {
        proximo_id = 1;
    }
    else if (!creditos_db.empty()) {
        int max_id = 0;
        for (const auto& c : creditos_db) {
            if (c.id > max_id) max_id = c.id;
        }
        if (proximo_id <= max_id) {
            proximo_id = max_id + 1;
        }
    }
}

int main(void) {
    Server svr; // Instancia del servidor web

    cargar_creditos(); // Carga los datos existentes antes de recibir peticiones

    // POST: Crea/Registra una nueva solicitud de crédito
    svr.Post("/producto", [&](const Request& req, Response& res) {
        // Cabeceras CORS obligatorias para permitir peticiones desde el navegador (Frontend)
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        try {
            json j_body = json::parse(req.body); // Parsea el JSON recibido en la petición
            Credito c_nuevo;

            // Valida que el JSON traiga todos los campos requeridos por el negocio
            if (!j_body.contains("cliente") || !j_body.contains("monto_solicitado") || !j_body.contains("tasa_interes") || !j_body.contains("plazo_meses") || !j_body.contains("estado")) {
                res.status = 400; // Bad Request
                res.set_content("Faltan campos obligatorios...", "text/plain; charset=utf-8");
                return;
            }
            from_json(j_body, c_nuevo); // Mapea los valores validados al nuevo objeto

            lock_guard<mutex> lock(db_mutex); // Bloqueo seguro para modificar la base de datos
            c_nuevo.id = proximo_id++;        // Asigna ID único e incrementa el contador
            creditos_db.push_back(c_nuevo);   // Guarda en memoria
            guardar_creditos_con_lock_adquirido(); // Persiste en el archivo físico

            json j_respuesta = c_nuevo;
            res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
            res.status = 201; // Created
        }
        catch (const exception& e) {
            res.status = 500; // Internal Server Error
            res.set_content("Error interno...", "text/plain; charset=utf-8");
        }
        });

    // GET: Recupera la lista completa de créditos
    svr.Get("/productos", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        lock_guard<mutex> lock(db_mutex); // Protege la lectura en caso de escrituras simultáneas
        json j_array_respuesta = creditos_db; // Convierte toda la lista a JSON
        res.set_content(j_array_respuesta.dump(4), "application/json; charset=utf-8");
        });

    // GET: Busca y devuelve un crédito específico usando una expresión regular para capturar el ID de la URL
    svr.Get(R"(/producto/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_credito = stoi(req.matches[1].str()); // Extrae el número ID de la URL

        lock_guard<mutex> lock(db_mutex);
        // Busca el ID dentro de la lista en memoria
        auto it = find_if(creditos_db.begin(), creditos_db.end(),
            [id_credito](const Credito& c) { return c.id == id_credito; });

        if (it != creditos_db.end()) {
            json j_respuesta = *it;
            res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8"); // Devuelve el crédito encontrado
        }
        else {
            res.status = 404; // Not Found
            res.set_content("Credito no encontrado...", "text/plain; charset=utf-8");
        }
        });

    // PUT: Actualiza los campos o el estado de un crédito existente
    svr.Put(R"(/producto/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_credito = stoi(req.matches[1].str());

        try {
            json j_actualizacion = json::parse(req.body);

            lock_guard<mutex> lock(db_mutex);
            auto it = find_if(creditos_db.begin(), creditos_db.end(),
                [id_credito](const Credito& c) { return c.id == id_credito; });

            if (it != creditos_db.end()) {
                // Actualiza selectivamente solo los campos que vengan en el cuerpo del JSON
                if (j_actualizacion.contains("cliente")) it->cliente = j_actualizacion["cliente"].get<string>();
                if (j_actualizacion.contains("monto_solicitado")) it->monto_solicitado = j_actualizacion["monto_solicitado"].get<double>();
                if (j_actualizacion.contains("tasa_interes")) it->tasa_interes = j_actualizacion["tasa_interes"].get<double>();
                if (j_actualizacion.contains("plazo_meses")) it->plazo_meses = j_actualizacion["plazo_meses"].get<int>();
                if (j_actualizacion.contains("estado")) it->estado = j_actualizacion["estado"].get<string>();

                guardar_creditos_con_lock_adquirido(); // Guarda los cambios en el archivo

                json j_respuesta = *it;
                res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
            }
            else {
                res.status = 404;
                res.set_content("Registro de credito no encontrado", "text/plain; charset=utf-8");
            }
        }
        catch (const exception& e) {
            res.status = 400;
            res.set_content("Error en la actualizacion...", "text/plain; charset=utf-8");
        }
        });

    // DELETE: Elimina por completo un registro de crédito del sistema
    svr.Delete(R"(/producto/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_credito = stoi(req.matches[1].str());

        lock_guard<mutex> lock(db_mutex);
        auto it = find_if(creditos_db.begin(), creditos_db.end(),
            [id_credito](const Credito& c) { return c.id == id_credito; });

        if (it != creditos_db.end()) {
            creditos_db.erase(it); // Borra el elemento del vector
            guardar_creditos_con_lock_adquirido(); // Sincroniza el cambio en el archivo
            res.status = 204; // No Content (Operación exitosa sin cuerpo de respuesta)
        }
        else {
            res.status = 404;
            res.set_content("Credito no encontrado", "text/plain; charset=utf-8");
        }
        });

    // OPTIONS: Responde a las peticiones pre-vuelo (Preflight) de los navegadores para autorizar el CORS
    svr.Options(R"(.*)", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.status = 204;
        });

    // GET (" / "): Carga y sirve el frontend visual (HTML) cuando entras a la raíz del servidor
    svr.Get("/", [](const Request& req, Response& res) {
        ifstream archivo("index.html");
        if (archivo.is_open()) {
            stringstream buffer;
            buffer << archivo.rdbuf(); // Lee el archivo HTML completo
            res.set_content(buffer.str(), "text/html; charset=utf-8");
        }
        else {
            res.status = 500;
            res.set_content("Error: No se encontro el panel index.html...", "text/plain; charset=utf-8");
        }
        });

    cout << "Servidor de Gestion de Creditos iniciado en http://localhost:8080" << endl;

    // El servidor empieza a escuchar activamente peticiones en el puerto 8080
    svr.listen("0.0.0.0", 8080);

    return 0;
}