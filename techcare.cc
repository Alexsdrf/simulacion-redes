// Escenario del proyecto, compuesto por dos redes locales y un enlace WAN hacia un nodo remoto
// Configura el tráfico de vídeo y tickets y exporta las métricas de cada réplica

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/traffic-control-module.h"
#include "conmutador.h"
#include "observador-video.h"
#include "observadores.h"
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace ns3;

// La capacidad de los enlaces CSMA es fija y la de la WAN se configura al ejecutar el programa
const DataRate TASA_LAN("100Mbps");
const Time RETARDO_LAN = NanoSeconds(250);
const Time RETARDO_WAN = MilliSeconds(15);
// Los emisores se detienen un segundo antes del final para que puedan llegar los paquetes en tránsito
const Time INICIO = Seconds(2);
const Time FIN_ENVIOS = Seconds(119);
const Time FIN_SIMULACION = Seconds(120);
// Cada subred /24 admite 253 puestos tras reservar una dirección para el router
const uint32_t MAX_PUESTOS = 253;
// El tamaño de la petición más los 22 bytes de cabecera debe caber en un segmento de 536 bytes
const uint32_t MAX_DATOS_PETICION = 514;
const uint16_t PUERTO_VIDEO = 9000;
const uint16_t PUERTO_HTTP = 80;

// Parámetros de la simulación, configurables por línea de comandos
struct Parametros {
    DataRate tasaWan = DataRate("20Mbps");
    uint32_t tickets = 20;
    uint32_t llamadas = 10;
    uint32_t tamPeticion = 328;
    uint32_t replicas = 1;
    bool pcap = false;
};

// Conecta los puestos y el router al conmutador de una sala, con un enlace CSMA para cada uno
NetDeviceContainer ConectarSala(NodeContainer c_terminales, Ptr<Node> n_router) {
    Ptr<Conmutador> n_conmutador = CreateObject<Conmutador>();
    c_terminales.Add(n_router);
    return n_conmutador->Add(c_terminales);
}

// Instala el emisor y el receptor de uno de los dos sentidos de una videollamada
void InstalarVideo(Ptr<Node> n_emisor, Ptr<Node> n_receptor, Ipv4Address destino, uint16_t puerto,
                   std::vector<ObservadorVideo>& observadores) {
    InetSocketAddress direccion(destino, puerto);
    // El receptor se activa antes que el emisor y lee la cabecera de medida de cada paquete
    PacketSinkHelper h_receptor("ns3::UdpSocketFactory", direccion);
    h_receptor.SetAttribute("EnableSeqTsSizeHeader", BooleanValue(true));
    ApplicationContainer c_receptor = h_receptor.Install(n_receptor);
    c_receptor.Start(Seconds(0));

    // Configuración de los tiempos ON/OFF
    Ptr<ExponentialRandomVariable> duracionOn = CreateObject<ExponentialRandomVariable>();
    duracionOn->SetAttribute("Mean", DoubleValue(0.2));
    Ptr<ExponentialRandomVariable> duracionOff = CreateObject<ExponentialRandomVariable>();
    duracionOff->SetAttribute("Mean", DoubleValue(0.6));

    // Prepara un sentido de una videollamada
    Ptr<RandomSizeOnOffApplication> emisor = CreateObject<RandomSizeOnOffApplication>();
    emisor->SetAttribute("Remote", AddressValue(direccion));
    emisor->SetAttribute("OnTime", PointerValue(duracionOn));
    emisor->SetAttribute("OffTime", PointerValue(duracionOff));
    emisor->SetAttribute("EnableSeqTsSizeHeader", BooleanValue(true));
    n_emisor->AddApplication(emisor);
    emisor->SetStartTime(INICIO);
    emisor->SetStopTime(FIN_ENVIOS);
    observadores.emplace_back(emisor, c_receptor.Get(0));
}

// Instala un servidor HTTP en el nodo remoto y un cliente en cada puesto
void InstalarTickets(const NodeContainer& c_tickets, Ptr<Node> n_remoto,
                     Ptr<ThreeGppHttpServer> servidor, Ipv4Address ipRemota, uint32_t tamPeticion,
                     std::vector<VigilaHTTP>& observadores, std::vector<double>& ttfb,
                     std::vector<double>& descargas) {
    const InetSocketAddress direccion(ipRemota, PUERTO_HTTP);
    Ptr<ThreeGppHttpVariables> variablesServidor = CreateObject<ThreeGppHttpVariables>();
    variablesServidor->SetAttribute("MainObjectGenerationDelay", TimeValue(MilliSeconds(100)));
    variablesServidor->SetAttribute("EmbeddedObjectSizeMean", UintegerValue(82623));
    variablesServidor->SetAttribute("EmbeddedObjectSizeStdDev", UintegerValue(1343689));
    // ns-3.43 usa dirección y puerto por separado. Las versiones nuevas usan Local.
    const bool direccionCompleta = servidor->SetAttributeFailSafe("Local", AddressValue(direccion));
    if (!direccionCompleta) {
        servidor->SetAttribute("LocalAddress", AddressValue(ipRemota));
        servidor->SetAttribute("LocalPort", UintegerValue(PUERTO_HTTP));
    }
    servidor->SetAttribute("Variables", PointerValue(variablesServidor));
    n_remoto->AddApplication(servidor);
    servidor->SetStartTime(Seconds(0));

    // Cada cliente genera su tiempo de lectura y registra sus medidas
    ThreeGppHttpClientHelper h_cliente(direccionCompleta ? Address(direccion) : Address(ipRemota));

    for (uint32_t i = 0; i < c_tickets.GetN(); i++) {
        Ptr<ThreeGppHttpVariables> variables = CreateObject<ThreeGppHttpVariables>();
        variables->SetAttribute("RequestSize", UintegerValue(tamPeticion));
        variables->SetAttribute("ReadingTimeMean", TimeValue(Seconds(5)));
        h_cliente.SetAttribute("Variables", PointerValue(variables));
        ApplicationContainer c_cliente = h_cliente.Install(c_tickets.Get(i));
        c_cliente.Start(INICIO);
        c_cliente.Stop(FIN_ENVIOS);
        observadores.emplace_back(c_cliente.Get(0), ttfb, descargas);
    }
}

// Muestra las métricas de vídeo de una llamada en un sentido
void MostrarVideo(const char* sentido, uint32_t llamada, ObservadorVideo& observador) {
    std::cout << "Video | llamada=" << llamada << " | sentido=" << sentido
              << " | enviados=" << observador.PaquetesTx()
              << " | recibidos=" << observador.PaquetesRx()
              << " | retardo P95=" << observador.RetardoP95Ms() << " ms"
              << " | jitter medio=" << observador.JitterMs() << " ms"
              << " | perdida=" << observador.PerdidaPorcentaje() << " %\n";
}

// Configuración del escenario
void Simular(const Parametros& p, uint32_t replica) {
    Ptr<ThreeGppHttpServer> servidor;
    if (p.tickets > 0)
        servidor = CreateObject<ThreeGppHttpServer>();

    // Crea los puestos de ambas salas y los dos extremos del enlace WAN
    NodeContainer c_tickets;
    c_tickets.Create(p.tickets);
    NodeContainer c_video;
    c_video.Create(p.llamadas);
    Ptr<Node> n_router = CreateObject<Node>();
    Ptr<Node> n_remoto = CreateObject<Node>();
    NodeContainer c_extremos(n_router, n_remoto);

    // Desactiva IPv6 e instala la pila IPv4 en los puestos, router frontera y el nodo remoto
    InternetStackHelper h_pila;
    h_pila.SetIpv6StackInstall(false);
    h_pila.Install(c_tickets);
    h_pila.Install(c_video);
    h_pila.Install(c_extremos);

    // Cada sala tiene su propio conmutador y ambas comparten el enlace WAN
    NetDeviceContainer c_lanTickets = ConectarSala(c_tickets, n_router);
    NetDeviceContainer c_lanVideo = ConectarSala(c_video, n_router);
    PointToPointHelper h_wan;
    h_wan.SetDeviceAttribute("DataRate", DataRateValue(p.tasaWan));
    h_wan.SetChannelAttribute("Delay", TimeValue(RETARDO_WAN));
    NetDeviceContainer c_wan = h_wan.Install(c_extremos);

    // Cada extremo de la WAN tiene una cola con disciplina FIFO
    TrafficControlHelper h_control;
    h_control.SetRootQueueDisc("ns3::FifoQueueDisc", "MaxSize", StringValue("100p"));
    QueueDiscContainer c_fifos = h_control.Install(c_wan);

    std::vector<VigilaCola> colasWan;
    colasWan.reserve(c_wan.GetN());
    const char* sentidos[] = {"subida", "bajada"};
    for (uint32_t i = 0; i < c_wan.GetN(); i++) {
        Ptr<PointToPointNetDevice> interfaz = c_wan.Get(i)->GetObject<PointToPointNetDevice>();
        colasWan.emplace_back(c_fifos.Get(i), interfaz->GetQueue(), sentidos[i], replica);
    }

    // Asigna una subred a cada sala y otra a la WAN, además de calcular y rellenar las rutas
    Ipv4AddressHelper h_ip("10.1.1.0", "255.255.255.0");
    h_ip.Assign(c_lanTickets);
    h_ip.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer ipVideo = h_ip.Assign(c_lanVideo);
    h_ip.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4Address ipRemota = h_ip.Assign(c_wan).GetAddress(1);
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();
    // Muestra los resultados de la ejecucion, réplica de cierta configuracion
    if (p.pcap) {
        std::string prefijo = "techcare-wan";
        if (p.replicas > 1)
            prefijo += "-replica-" + std::to_string(replica);
        h_wan.EnablePcap(prefijo, c_wan);
    }

    // Cada llamada tiene dos flujos con observadores y secuencias aleatorias independientes
    std::vector<ObservadorVideo> subida;
    std::vector<ObservadorVideo> bajada;
    subida.reserve(p.llamadas);
    bajada.reserve(p.llamadas);
    for (uint32_t i = 0; i < p.llamadas; i++) {
        const uint16_t puerto = PUERTO_VIDEO + i;
        InstalarVideo(c_video.Get(i), n_remoto, ipRemota, puerto, subida);
        InstalarVideo(n_remoto, c_video.Get(i), ipVideo.GetAddress(i), puerto, bajada);
    }

    // Los clientes HTTP comparten los vectores con los tiempos de las páginas completadas
    std::vector<double> ttfb;
    std::vector<double> descargas;
    std::vector<VigilaHTTP> observadoresHttp;
    observadoresHttp.reserve(p.tickets);
    if (p.tickets > 0) {
        InstalarTickets(c_tickets, n_remoto, servidor, ipRemota, p.tamPeticion,
                       observadoresHttp, ttfb, descargas);
    }

    Simulator::Stop(FIN_SIMULACION);
    Simulator::Run();

    // La primera línea identifica la configuración y la réplica
    std::cout << std::setprecision(10)
              << "WAN=" << p.tasaWan.GetBitRate() << " bit/s"
              << " | puestos de tickets=" << p.tickets << " | llamadas=" << p.llamadas
              << " | peticion HTTP=" << p.tamPeticion << " B"
              << " | replica=" << replica << '\n';
    for (uint32_t i = 0; i < p.llamadas; i++) {
        MostrarVideo("subida", i + 1, subida[i]);
        MostrarVideo("bajada", i + 1, bajada[i]);
    }

    if (p.tickets > 0) {
        // Se cuentan todas las peticiones y se calculan los percentiles con las páginas completadas
        uint32_t peticiones = 0;
        for (const VigilaHTTP& observador : observadoresHttp)
            peticiones += observador.Peticiones();
        std::cout << "Tickets | peticiones=" << peticiones
                  << " | paginas completas=" << descargas.size()
                  << " | TTFB P95=" << Percentil95(ttfb) << " ms"
                  << " | descarga P95=" << Percentil95(descargas) << " s\n";
    }

    Simulator::Destroy();
}

// Lee y comprueba los parámetros antes de iniciar la simulación
int main(int argc, char* argv[]) {
    Parametros p;
    CommandLine cmd;
    cmd.AddValue("tasaWan", "Capacidad WAN por sentido", p.tasaWan);
    cmd.AddValue("tickets", "Puestos activos de tickets", p.tickets);
    cmd.AddValue("llamadas", "Videollamadas activas en ambos sentidos", p.llamadas);
    cmd.AddValue("tamPeticion", "Octetos/bytes de datos de cada peticion HTTP", p.tamPeticion);
    cmd.AddValue("replicas", "Numero de replicas en la misma ejecucion", p.replicas);
    cmd.AddValue("pcap", "Guardar las capturas del enlace WAN", p.pcap);
    cmd.Parse(argc, argv);

    // Valida la tasa WAN, el número máximo de puestos y que haya al menos un servicio activo
    if (p.tasaWan.GetBitRate() == 0 || p.tickets > MAX_PUESTOS || p.llamadas > MAX_PUESTOS ||
        (p.tickets == 0 && p.llamadas == 0)) {
        std::cerr << "La tasa debe ser positiva. Activa al menos un puesto y hasta "
                  << MAX_PUESTOS << " puestos por sala.\n";
        return 1;
    }
    if (p.tickets > 0 && (p.tamPeticion == 0 || p.tamPeticion > MAX_DATOS_PETICION)) {
        std::cerr << "Para activar tickets, indica --tamPeticion entre 1 y "
                  << MAX_DATOS_PETICION << " bytes. "
                  << "El modelo HTTP requiere una peticion por segmento TCP.\n";
        return 1;
    }
    if (p.replicas == 0) {
        std::cerr << "Indica al menos una replica\n";
        return 1;
    }

    Config::SetDefault("ns3::CsmaChannel::DataRate", DataRateValue(TASA_LAN));
    Config::SetDefault("ns3::CsmaChannel::Delay", TimeValue(RETARDO_LAN));

    // Indica cuántas veces se tiene que repetir el mismo escenario
    for (uint32_t i = 0; i < p.replicas; i++)
        Simular(p, i + 1);
    return 0;
}
