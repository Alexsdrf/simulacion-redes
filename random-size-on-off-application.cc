// Implementación de la fuente UDP de vídeo

#include "random-size-on-off-application.h"
#include "ns3/abort.h"
#include "ns3/boolean.h"
#include "ns3/log.h"
#include "ns3/pointer.h"
#include "ns3/simulator.h"
#include "ns3/string.h"
#include "ns3/udp-socket-factory.h"
#include "ns3/uinteger.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("RandomSizeOnOffApplication");
NS_OBJECT_ENSURE_REGISTERED(RandomSizeOnOffApplication);

// Registra la aplicación en ns-3 con los atributos que admite y las trazas que ofrece
TypeId RandomSizeOnOffApplication::GetTypeId() {
    static TypeId tid =
        TypeId("ns3::RandomSizeOnOffApplication")
            .SetParent<Application>()
            .SetGroupName("Applications")
            .AddConstructor<RandomSizeOnOffApplication>()
            .AddAttribute("Remote",
                          "Dirección destino",
                          AddressValue(),
                          MakeAddressAccessor(&RandomSizeOnOffApplication::m_peer),
                          MakeAddressChecker())
            .AddAttribute("Protocol",
                          "Protocolo que se usa",
                          TypeIdValue(UdpSocketFactory::GetTypeId()),
                          MakeTypeIdAccessor(&RandomSizeOnOffApplication::m_protocol),
                          MakeTypeIdChecker())
            .AddAttribute("OnTime",
                          "Duracion del estado ON",
                          StringValue("ns3::ConstantRandomVariable[Constant=1.0]"),
                          MakePointerAccessor(&RandomSizeOnOffApplication::m_onTime),
                          MakePointerChecker<RandomVariableStream>())
            .AddAttribute("OffTime",
                          "Duracion del estado OFF",
                          StringValue("ns3::ConstantRandomVariable[Constant=0.0]"),
                          MakePointerAccessor(&RandomSizeOnOffApplication::m_offTime),
                          MakePointerChecker<RandomVariableStream>())
            .AddAttribute("DataRate",
                          "Tasa de transmision durante el estado ON",
                          DataRateValue(DataRate("1.5Mbps")),
                          MakeDataRateAccessor(&RandomSizeOnOffApplication::m_tasa),
                          MakeDataRateChecker())
            .AddAttribute("MinPacketSize",
                          "Tamano minimo de paquete, en octetos/bytes",
                          UintegerValue(1000),
                          MakeUintegerAccessor(&RandomSizeOnOffApplication::m_tamanoMinimo),
                          MakeUintegerChecker<uint32_t>(1))
            .AddAttribute("MaxPacketSize",
                          "Tamano maximo de paquete, en octetos/bytes",
                          UintegerValue(1200),
                          MakeUintegerAccessor(&RandomSizeOnOffApplication::m_tamanoMaximo),
                          MakeUintegerChecker<uint32_t>(1))
            .AddAttribute("MaxBytes",
                          "Numero maximo de bytes a enviar",
                          UintegerValue(0),
                          MakeUintegerAccessor(&RandomSizeOnOffApplication::m_maxBytes),
                          MakeUintegerChecker<uint64_t>())
            .AddAttribute("EnableSeqTsSizeHeader",
                          "Anade SeqTsSizeHeader para medir retardo y jitter",
                          BooleanValue(false),
                          MakeBooleanAccessor(&RandomSizeOnOffApplication::m_habilitarSeqTsSize),
                          MakeBooleanChecker())
            .AddTraceSource("Tx",
                            "Paquete transmitido.",
                            MakeTraceSourceAccessor(&RandomSizeOnOffApplication::m_txTrace),
                            "ns3::Packet::TracedCallback")
            .AddTraceSource("TxWithAddresses",
                            "Paquete transmitido con direcciones",
                            MakeTraceSourceAccessor(
                                &RandomSizeOnOffApplication::m_txTraceWithAddresses),
                            "ns3::Packet::TwoAddressTracedCallback")
            .AddTraceSource("TxWithSeqTsSize",
                            "Paquete transmitido con SeqTsSizeHeader",
                            MakeTraceSourceAccessor(
                                &RandomSizeOnOffApplication::m_txTraceWithSeqTsSize),
                            "ns3::PacketSink::SeqTsSizeCallback");
    return tid;
}

// Inicializa los contadores y la variable aleatoria para el tamaño de los paquetes
RandomSizeOnOffApplication::RandomSizeOnOffApplication()
    : m_tamano(CreateObject<UniformRandomVariable>()),
      m_tasa(DataRate("1.5Mbps")),
      m_tamanoMinimo(1000),
      m_tamanoMaximo(1200),
      m_maxBytes(0),
      m_bytesEnviados(0),
      m_secuencia(0),
      m_habilitarSeqTsSize(false),
      m_enviando(false),
      m_tamanoPendiente(0),
      m_instanteEnvio(Seconds(0)),
      m_tiempoResidual(Seconds(0)),
      m_tieneResidual(false) {}

// El cierre del socket y la cancelación de eventos se hacen en StopApplication
RandomSizeOnOffApplication::~RandomSizeOnOffApplication() {}

// Fija el límite de bytes que puede transmitir el emisor
void RandomSizeOnOffApplication::SetMaxBytes(uint64_t maxBytes) {
    m_maxBytes = maxBytes;
}

// Abre el socket, fija el destino y programa el comienzo del primer periodo activo
void RandomSizeOnOffApplication::StartApplication() {
    NS_LOG_FUNCTION(this);

    m_socket = Socket::CreateSocket(GetNode(), m_protocol);
    if (m_socket->Bind() == -1)
        NS_FATAL_ERROR("No se pudo enlazar el socket de RandomSizeOnOffApplication");
    m_socket->Connect(m_peer);
    m_enviando = false;
    ScheduleStartEvent();
}

// Cancela los eventos pendientes y cierra el socket al detener la aplicación
void RandomSizeOnOffApplication::StopApplication() {
    NS_LOG_FUNCTION(this);

    CancelEvents();
    if (m_socket)
        m_socket->Close();
}

// Cancela el envío y el cambio de estado programados y descarta la espera guardada
void RandomSizeOnOffApplication::CancelEvents() {
    m_eventoArranqueParada.Cancel();
    m_eventoEnvio.Cancel();
    m_tieneResidual = false;
    m_tiempoResidual = Seconds(0);
}

// Obtiene la duración del periodo OFF y programa el comienzo del siguiente periodo ON
void RandomSizeOnOffApplication::ScheduleStartEvent() {
    const Time intervaloOff = Seconds(m_offTime->GetValue());
    m_eventoArranqueParada = Simulator::Schedule(intervaloOff,
                                                 &RandomSizeOnOffApplication::StartSending,
                                                 this);
}

// Obtiene la duración del periodo ON y programa el paso al estado OFF
void RandomSizeOnOffApplication::ScheduleStopEvent() {
    const Time intervaloOn = Seconds(m_onTime->GetValue());
    m_eventoArranqueParada =
        Simulator::Schedule(intervaloOn, &RandomSizeOnOffApplication::StopSending, this);
}

// Inicia el periodo ON y reanuda la espera del envío pendiente cuando corresponde
void RandomSizeOnOffApplication::StartSending() {
    NS_LOG_FUNCTION(this);

    m_enviando = true;
    ScheduleStopEvent();
    if (m_tieneResidual) {
        m_instanteEnvio = Simulator::Now() + m_tiempoResidual;
        m_eventoEnvio = Simulator::Schedule(m_tiempoResidual,
                                            &RandomSizeOnOffApplication::SendPacket,
                                            this);
        m_tieneResidual = false;
    } else
        ScheduleNextTx();
}

// Pasa al estado OFF y guarda el tiempo restante hasta el envío pendiente
void RandomSizeOnOffApplication::StopSending() {
    NS_LOG_FUNCTION(this);

    m_enviando = false;
    if (m_eventoEnvio.IsPending()) {
        m_tiempoResidual = m_instanteEnvio - Simulator::Now();
        m_tieneResidual = true;
        m_eventoEnvio.Cancel();
    }
    ScheduleStartEvent();
}

// Construye el paquete pendiente, lo entrega al socket y programa el siguiente envío
void RandomSizeOnOffApplication::SendPacket() {
    NS_LOG_FUNCTION(this);

    if (!m_enviando)
        return;

    const uint32_t tamano = m_tamanoPendiente;
    Ptr<Packet> paquete;
    Ptr<const Packet> contenido;
    SeqTsSizeHeader cabecera;
    Address desde;
    Address hasta;

    if (m_habilitarSeqTsSize) {
        // La cabecera se incluye en el tamaño total y permite identificar el paquete recibido
        cabecera.SetSeq(m_secuencia++);
        cabecera.SetSize(tamano);
        NS_ABORT_IF(tamano < cabecera.GetSerializedSize());
        paquete = Create<Packet>(tamano - cabecera.GetSerializedSize());
        m_socket->GetSockName(desde);
        m_socket->GetPeerName(hasta);
        contenido = paquete->Copy();
        paquete->AddHeader(cabecera);
    } else
        paquete = Create<Packet>(tamano);

    // Las trazas de envío se emiten cuando el socket acepta el paquete completo
    const int enviado = m_socket->Send(paquete);
    if (enviado == static_cast<int>(paquete->GetSize())) {
        m_bytesEnviados += tamano;
        if (m_habilitarSeqTsSize)
            m_txTraceWithSeqTsSize(contenido, desde, hasta, cabecera);
        m_txTrace(paquete);
        m_socket->GetSockName(desde);
        m_txTraceWithAddresses(paquete, desde, m_peer);
    } else
        NS_LOG_DEBUG("No se pudo enviar el paquete completo: " << enviado << " de " << paquete->GetSize());


    // Si se ha alcanzado el límite, se cancelan los eventos que aún quedan programados
    if (m_maxBytes > 0 && m_bytesEnviados >= m_maxBytes) {
        m_enviando = false;
        CancelEvents();
        return;
    }

    ScheduleNextTx();
}

// Obtiene el tamaño del siguiente paquete y calcula el intervalo al dividir sus bits por la tasa en ON
void RandomSizeOnOffApplication::ScheduleNextTx() {
    m_tamanoPendiente = m_tamano->GetInteger(m_tamanoMinimo, m_tamanoMaximo);
    const Time intervalo = Seconds((m_tamanoPendiente * 8.0) / m_tasa.GetBitRate());
    m_instanteEnvio = Simulator::Now() + intervalo;
    m_eventoEnvio = Simulator::Schedule(intervalo,
                                        &RandomSizeOnOffApplication::SendPacket,
                                        this);
}

}
