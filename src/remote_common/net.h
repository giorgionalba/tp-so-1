#ifndef NET_H
#define NET_H

#include <stddef.h>

/* Helpers TCP compartidos por remote_adapter (servidor) y remote_player
 * (cliente). Todas las funciones devuelven -1 con errno seteado ante error;
 * las que abren un socket devuelven el descriptor. */

/* Abre un socket de escucha en todas las interfaces, listo para aceptar. */
int net_listen(unsigned short port);

/* Espera una conexion hasta timeout_sec y la acepta. Si nadie se conecta a
 * tiempo devuelve -1 con errno = ETIMEDOUT: nunca espera para siempre, porque
 * el master se queda esperando a que el adapter termine y un accept eterno lo
 * colgaria a el tambien. */
int net_accept(int listen_fd, unsigned int timeout_sec);

/* Conecta a host:port. host puede ser nombre o IP (v4 o v6). */
int net_connect(const char *host, unsigned short port);

/* Igual que net_connect pero reintentando hasta timeout_sec. Al adapter lo
 * lanza el master, asi que puede no estar escuchando todavia cuando arranca el
 * remote_player; TCP no ofrece forma de esperar a que aparezca un listener que
 * no sea reintentar. */
int net_connect_retry(const char *host, unsigned short port, unsigned int timeout_sec);

void net_close(int fd);

/* Envian/reciben exactamente len bytes, cubriendo envios y lecturas
 * parciales. Devuelven 0 si se completaron, -1 si no. Que el otro extremo
 * cierre la conexion se reporta como error con errno = ECONNRESET, para que
 * el llamador trate una desconexion igual que cualquier otra caida. */
int send_all(int fd, const void *buf, size_t len);
int recv_all(int fd, void *buf, size_t len);

#endif
