// Observadores de tiempos HTTP y eventos de las colas WAN

#ifndef OBSERVADORES_TECHCARE_H
#define OBSERVADORES_TECHCARE_H

#include "ns3/packet.h"
#include "ns3/queue-disc.h"
#include "ns3/queue.h"
#include "ns3/three-gpp-http-client.h"
#include <vector>

// Observa las peticiones y las descargas de un cliente HTTP
class VigilaHTTP {
public:
    // Conecta las trazas del cliente y recibe los vectores compartidos de todos los puestos
    VigilaHTTP(ns3::Ptr<ns3::Application> cliente, std::vector<double>& ttfb, std::vector<double>& descargas);
    // Devuelve el número de peticiones del cliente
    uint32_t Peticiones() const;
    // Las tres trazas marcan la petición, el primer dato de respuesta y la página completa
    void Peticion(ns3::Ptr<const ns3::Packet> paquete);
    void PrimerDato(ns3::Ptr<const ns3::Packet> paquete);
    void Pagina(ns3::Ptr<const ns3::ThreeGppHttpClient> cliente, const ns3::Time& tiempo,
                uint32_t objetos, uint32_t bytes);

private:
    // Vectores compartidos para las medidas y estado de la petición en curso
    std::vector<double>* m_ttfb;
    std::vector<double>* m_descargas;
    ns3::Time m_inicio;
    uint32_t m_peticiones = 0;
    bool m_esperaPrimerDato = false;
    double m_primerDatoMs = 0.0;
};

// Observa una cola de la WAN en sentido de subida o de bajada
class VigilaCola {
public:
    VigilaCola(ns3::Ptr<ns3::QueueDisc> control, ns3::Ptr<ns3::Queue<ns3::Packet>> dispositivo,
               const char* sentido, uint32_t replica);

    // Eventos de la cola FIFO
    void EncolaControl(ns3::Ptr<const ns3::QueueDiscItem> item);
    void DesencolaControl(ns3::Ptr<const ns3::QueueDiscItem> item);
    void DescartaControl(ns3::Ptr<const ns3::QueueDiscItem> item);
    // Eventos de la cola del dispositivo
    void EncolaDispositivo(ns3::Ptr<const ns3::Packet> paquete);
    void DesencolaDispositivo(ns3::Ptr<const ns3::Packet> paquete);
    void DescartaDispositivo(ns3::Ptr<const ns3::Packet> paquete);

private:
    // Escribe el instante, el identificador del paquete y la ocupación de la cola
    void Escribe(const char* nivel, const char* evento, uint64_t uid, uint32_t ocupacion);
    ns3::Ptr<ns3::QueueDisc> m_control;
    ns3::Ptr<ns3::Queue<ns3::Packet>> m_dispositivo;
    const char* m_sentido;
    uint32_t m_replica;
};

#endif
