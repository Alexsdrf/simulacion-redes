// Observador de un flujo UDP de vídeo, utiliza las trazas del emisor y del receptor para contar paquetes
// Mide el retardo a partir de la marca temporal de envío y calcula el jitter a partir de
// la diferencia entre los retardos de paquetes recibidos consecutivamente

#ifndef OBSERVADOR_VIDEO_H
#define OBSERVADOR_VIDEO_H

#include <cstdint>
#include <vector>
#include "ns3/address.h"
#include "ns3/average.h"
#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/seq-ts-size-header.h"
#include "random-size-on-off-application.h"

// Ordena las muestras y calcula el percentil 95, también se utiliza con las medidas HTTP
double Percentil95(std::vector<double>& muestras);

class ObservadorVideo {
  public:
    // Conectan el observador a las trazas de envío y recepción
    ObservadorVideo(ns3::Ptr<ns3::RandomSizeOnOffApplication> emisor, ns3::Ptr<ns3::Application> receptor);
    double RetardoP95Ms();
    double JitterMs() const;
    // Contadores de paquetes enviados y recibidos y porcentaje de pérdida
    uint64_t PaquetesTx() const;
    uint64_t PaquetesRx() const;
    double PerdidaPorcentaje() const;

    // Estas funciones se llaman cuando se envía o se recibe un paquete
    void RecibeTx(ns3::Ptr<const ns3::Packet> paquete, const ns3::Address& desde, const ns3::Address& hasta, const ns3::SeqTsSizeHeader& cabecera);
    void RecibeRx(ns3::Ptr<const ns3::Packet> paquete, const ns3::Address& desde, const ns3::Address& hasta, const ns3::SeqTsSizeHeader& cabecera);

  private:
    // Se guardan las muestras de retardo para el P95 y el último retardo para el cálculo del jitter
    std::vector<double> m_retardos;
    ns3::Average<double> m_jitter;
    uint64_t m_tx{0};
    uint64_t m_rx{0};
    bool m_hayRetardoAnterior{false};
    double m_retardoAnterior{0.0};
};

#endif
