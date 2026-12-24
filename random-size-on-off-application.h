// Generador de tráfico UDP de vídeo con periodos ON y OFF y tamaño de paquete variable
// Calcula la espera de cada envío a partir del tamaño del paquete y de la tasa durante ON

#ifndef RANDOM_SIZE_ON_OFF_APPLICATION_H
#define RANDOM_SIZE_ON_OFF_APPLICATION_H

#include "ns3/address.h"
#include "ns3/application.h"
#include "ns3/data-rate.h"
#include "ns3/event-id.h"
#include "ns3/nstime.h"
#include "ns3/ptr.h"
#include "ns3/random-variable-stream.h"
#include "ns3/seq-ts-size-header.h"
#include "ns3/socket.h"
#include "ns3/traced-callback.h"

namespace ns3 {

class RandomSizeOnOffApplication : public Application {
  public:
    static TypeId GetTypeId();

    // Inicializa los atributos y el estado del emisor
    RandomSizeOnOffApplication();
    ~RandomSizeOnOffApplication() override;

    // Fija el límite de bytes que puede emitir la aplicación
    void SetMaxBytes(uint64_t maxBytes);

  protected:
    void StartApplication() override;
    void StopApplication() override;

  private:
    // Programan los cambios de estado y los envíos de paquetes
    void ScheduleStartEvent();
    void ScheduleStopEvent();
    void StartSending();
    void StopSending();
    void SendPacket();
    void ScheduleNextTx();
    void CancelEvents();

    // Datos del socket y variables aleatorias para las duraciones y los tamaños
    Ptr<Socket> m_socket;
    Address m_peer;
    TypeId m_protocol;
    Ptr<RandomVariableStream> m_onTime;
    Ptr<RandomVariableStream> m_offTime;
    Ptr<UniformRandomVariable> m_tamano;
    DataRate m_tasa;
    uint32_t m_tamanoMinimo;
    uint32_t m_tamanoMaximo;
    uint64_t m_maxBytes;
    uint64_t m_bytesEnviados;
    uint32_t m_secuencia;
    bool m_habilitarSeqTsSize;
    bool m_enviando;
    // Se guarda el envío pendiente para poder reanudarlo tras una pausa
    EventId m_eventoArranqueParada;
    EventId m_eventoEnvio;
    uint32_t m_tamanoPendiente;
    Time m_instanteEnvio;
    Time m_tiempoResidual;
    bool m_tieneResidual;

    // Las trazas proporcionan el paquete y pueden incluir las direcciones o la cabecera de medida
    TracedCallback<Ptr<const Packet>> m_txTrace;
    TracedCallback<Ptr<const Packet>, const Address&, const Address&> m_txTraceWithAddresses;
    TracedCallback<Ptr<const Packet>, const Address&, const Address&, const SeqTsSizeHeader&>
        m_txTraceWithSeqTsSize;
};

}

#endif
