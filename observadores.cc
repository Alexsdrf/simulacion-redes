// Implementación de los observadores de tickets HTTP y de las colas WAN
// Registra los tiempos de las páginas completas y muestra los eventos de cola mediante NS_LOG

#include "observadores.h"
#include "ns3/log.h"
#include "ns3/simulator.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("VigilaCola");

// Conecta las trazas HTTP para medir el TTFB y el tiempo de descarga
VigilaHTTP::VigilaHTTP(Ptr<Application> cliente, std::vector<double>& ttfb, std::vector<double>& descargas) : m_ttfb(&ttfb), m_descargas(&descargas) {
    cliente->TraceConnectWithoutContext("TxMainObjectRequest", MakeCallback(&VigilaHTTP::Peticion, this));
    cliente->TraceConnectWithoutContext("RxMainObjectPacket", MakeCallback(&VigilaHTTP::PrimerDato, this));
    cliente->TraceConnectWithoutContext("RxPage", MakeCallback(&VigilaHTTP::Pagina, this));
}

// Guarda el instante en que el cliente intenta enviar la petición
void VigilaHTTP::Peticion(Ptr<const Packet>) {
    m_inicio = Simulator::Now();
    m_peticiones++;
    m_esperaPrimerDato = true;
}

// Mide el TTFB cuando llega el primer paquete de la respuesta principal
void VigilaHTTP::PrimerDato(Ptr<const Packet>) {
    // La traza se emite con cada paquete de la respuesta
    if (m_esperaPrimerDato) {
        m_primerDatoMs = (Simulator::Now() - m_inicio).GetSeconds() * 1000.0;
        m_esperaPrimerDato = false;
    }
}

// Al completar la página, registra el TTFB y el tiempo total de descarga
void VigilaHTTP::Pagina(Ptr<const ThreeGppHttpClient>, const Time& tiempo, uint32_t, uint32_t) {
    m_ttfb->push_back(m_primerDatoMs);
    m_descargas->push_back(tiempo.GetSeconds());
}

// Devuelve el total de peticiones del cliente
uint32_t VigilaHTTP::Peticiones() const {
    return m_peticiones;
}

VigilaCola::VigilaCola(Ptr<QueueDisc> control, Ptr<Queue<Packet>> dispositivo,const char* sentido, uint32_t replica)
    : m_control(control), m_dispositivo(dispositivo), m_sentido(sentido), m_replica(replica) {
    // Conecta las trazas de entrada, salida y descarte de la cola FIFO
    control->TraceConnectWithoutContext("Enqueue", MakeCallback(&VigilaCola::EncolaControl, this));
    control->TraceConnectWithoutContext("Dequeue", MakeCallback(&VigilaCola::DesencolaControl, this));
    control->TraceConnectWithoutContext("Drop", MakeCallback(&VigilaCola::DescartaControl, this));

    // Conecta las trazas de la cola del dispositivo
    dispositivo->TraceConnectWithoutContext("Enqueue", MakeCallback(&VigilaCola::EncolaDispositivo, this));
    dispositivo->TraceConnectWithoutContext("Dequeue", MakeCallback(&VigilaCola::DesencolaDispositivo, this));
    dispositivo->TraceConnectWithoutContext("Drop", MakeCallback(&VigilaCola::DescartaDispositivo, this));
}

// Registra la entrada de un paquete en la cola FIFO
void VigilaCola::EncolaControl(Ptr<const QueueDiscItem> item) {
    Escribe("fifo", "entrada", item->GetPacket()->GetUid(), m_control->GetNPackets());
}

// Registra la salida de un paquete de la cola IFO
void VigilaCola::DesencolaControl(Ptr<const QueueDiscItem> item) {
    Escribe("fifo", "salida", item->GetPacket()->GetUid(), m_control->GetNPackets());
}

// Registra un descarte en la cola FIFO
void VigilaCola::DescartaControl(Ptr<const QueueDiscItem> item) {
    Escribe("fifo", "descarte", item->GetPacket()->GetUid(), m_control->GetNPackets());
}

// Registra la entrada de un paquete en la cola de la interfaz WAN
void VigilaCola::EncolaDispositivo(Ptr<const Packet> paquete) {
    Escribe("dispositivo", "entrada", paquete->GetUid(), m_dispositivo->GetNPackets());
}

// Registra la salida de un paquete de la cola de la interfaz WAN
void VigilaCola::DesencolaDispositivo(Ptr<const Packet> paquete) {
    Escribe("dispositivo", "salida", paquete->GetUid(), m_dispositivo->GetNPackets());
}

// Registra un descarte en la cola de la interfaz WAN
void VigilaCola::DescartaDispositivo(Ptr<const Packet> paquete) {
    Escribe("dispositivo", "descarte", paquete->GetUid(), m_dispositivo->GetNPackets());
}

// Escribe el instante en nanosegundos, el sentido, el nivel, el UID y la ocupación en paquetes
void VigilaCola::Escribe(const char* nivel, const char* evento, uint64_t uid, uint32_t ocupacion) {
    NS_LOG_INFO("replica=" << m_replica << " | t=" << Simulator::Now().GetNanoSeconds() << " ns | sentido=" << m_sentido
                     << " | cola=" << nivel << " | evento=" << evento << " | UID=" << uid
                     << " | ocupacion=" << ocupacion << " paquetes");
}
