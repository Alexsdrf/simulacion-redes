// Calcula el retardo, el jitter y la pérdida de paquetes para cada sentido de la videollamada

#include "observador-video.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include "ns3/application.h"
#include "ns3/log.h"
#include "ns3/simulator.h"

NS_LOG_COMPONENT_DEFINE("ObservadorVideo");

// Ordena las muestras y toma la posición correspondiente al 95 %
double Percentil95(std::vector<double>& muestras) {
    if (muestras.empty())
        return std::numeric_limits<double>::quiet_NaN();

    std::sort(muestras.begin(), muestras.end());
    const std::size_t posicion = (95 * muestras.size() + 99) / 100;
    return muestras[posicion - 1];
}

ObservadorVideo::ObservadorVideo(ns3::Ptr<ns3::RandomSizeOnOffApplication> emisor, ns3::Ptr<ns3::Application> receptor) {
    // Conecta la traza de transmisión del emisor con el observador
    emisor->TraceConnectWithoutContext("TxWithSeqTsSize", ns3::MakeCallback(&ObservadorVideo::RecibeTx, this));
    // Conecta la traza de recepción que proporciona la marca temporal del paquete
    receptor->TraceConnectWithoutContext("RxWithSeqTsSize", ns3::MakeCallback(&ObservadorVideo::RecibeRx, this));
}

// Registra un paquete aceptado por el socket del emisor
void ObservadorVideo::RecibeTx(ns3::Ptr<const ns3::Packet>, const ns3::Address& desde, const ns3::Address& hasta, const ns3::SeqTsSizeHeader& cabecera) {
    m_tx++;
    NS_LOG_DEBUG("Tx " << desde << " -> " << hasta << " seq=" << cabecera.GetSeq() << " bytes=" << cabecera.GetSize());
}

// Registra la recepción y calcula el retardo a partir del instante de envío
void ObservadorVideo::RecibeRx(ns3::Ptr<const ns3::Packet>, const ns3::Address& desde, const ns3::Address& hasta, const ns3::SeqTsSizeHeader& cabecera) {
    m_rx++;
    const double retardo = (ns3::Simulator::Now() - cabecera.GetTs()).GetSeconds() * 1000.0;
    m_retardos.push_back(retardo);
    NS_LOG_DEBUG("Rx " << desde << " -> " << hasta << " seq=" << cabecera.GetSeq() << " retardo_ms=" << retardo);
    // El primer retardo sirve de referencia para calcular las variaciones a partir del segundo paquete
    if (m_hayRetardoAnterior)
        m_jitter.Update(std::fabs(retardo - m_retardoAnterior));
    m_retardoAnterior = retardo;
    m_hayRetardoAnterior = true;
}

// Devuelve el percentil 95 de los retardos medidos, en milisegundos
double ObservadorVideo::RetardoP95Ms() {
    return Percentil95(m_retardos);
}

// El cálculo del jitter medio requiere al menos dos paquetes recibidos
double ObservadorVideo::JitterMs() const {
    if (m_rx < 2)
        return std::numeric_limits<double>::quiet_NaN();
    return m_jitter.Mean();
}

// Devuelve el número de paquetes enviados en este sentido
uint64_t ObservadorVideo::PaquetesTx() const {
    return m_tx;
}

// Devuelve el número de paquetes recibidos
uint64_t ObservadorVideo::PaquetesRx() const {
    return m_rx;
}

// El porcentaje de pérdida se calcula cuando se ha enviado al menos un paquete
double ObservadorVideo::PerdidaPorcentaje() const {
    if (m_tx == 0)
        return std::numeric_limits<double>::quiet_NaN();
    return 100.0 * (1.0 - static_cast<double>(m_rx) / m_tx);
}
