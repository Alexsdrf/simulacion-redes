# Simulación y planificación de redes

Modelado de una red empresarial con servicios de videollamada y gestión de incidencias, con simulación de tráfico y métricas de latencia, jitter y pérdida de paquetes.

**Proyecto académico** · C++ · ns-3 · Wireshark

## Prueba rápida en Debian 13

Con los paquetes `build-essential`, `pkg-config`, `libns3-dev`, `libgsl-dev` y `libsqlite3-dev`, ejecuta `sh probar.sh` desde la raíz. El script compila en un directorio temporal y comprueba una videollamada y un puesto de incidencias por separado.

En la ejecución de referencia con ns-3.43 y 20 Mbps se recibieron los 4939 paquetes de subida y los 4876 de bajada. El cliente HTTP completó 30 páginas de 30 solicitudes, con un percentil 95 de 130,56 ms hasta el primer byte. Estas cifras corresponden al escenario simulado.

## Ejecución desde el árbol de ns-3

Copia los archivos `.cc` y `.h` juntos en `scratch/techcare/` dentro de ns-3. Desde la raíz de ns-3 ejecuta

```sh
./ns3 run "scratch/techcare/techcare --PrintHelp"
./ns3 run "scratch/techcare/techcare --tickets=0 --llamadas=1"
./ns3 run "scratch/techcare/techcare --tasaWan=20Mbps --tickets=20 --llamadas=10 --replicas=5"
```

Compara la llamada aislada con el tráfico combinado. El escenario de [TechCare](techcare.cc) permite observar el efecto de la carga sobre el retardo del vídeo y el tiempo hasta el primer byte de las respuestas. Conserva los resultados por réplica para distinguir la variabilidad entre ejecuciones.
