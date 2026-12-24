#include "conmutador.h"

#include "ns3/csma-helper.h"
#include "ns3/log.h"

NS_LOG_COMPONENT_DEFINE("Conmutador");

TypeId Conmutador::GetTypeId()
{
    static TypeId tid = TypeId("ns3::Conmutador")
                            .SetParent<Node>()
                            .SetGroupName("Network")
                            .AddConstructor<Conmutador>();
    return tid;
}

Conmutador::Conmutador() : Node()
{
    NS_LOG_FUNCTION_NOARGS();
    m_deviceFactory.SetTypeId("ns3::BridgeNetDevice");
    gestor = m_deviceFactory.Create<BridgeNetDevice>();
    AddDevice(gestor);
}

NetDeviceContainer Conmutador::Add(NodeContainer nodos)
{
    NS_LOG_FUNCTION_NOARGS();
    CsmaHelper h_csma;
    NetDeviceContainer dispositivos;
    NodeContainer propio(this);

    for (NodeContainer::Iterator indice = nodos.Begin(); indice != nodos.End(); indice++)
    {
        NetDeviceContainer local = h_csma.Install(NodeContainer(propio, NodeContainer(*indice)));
        gestor->AddBridgePort(local.Get(0));
        dispositivos.Add(local.Get(1));
    }

    return dispositivos;
}
