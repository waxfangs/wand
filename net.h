/* WAND - one https question. 1: answered; status, and where it points to if it's moved. 0: why says what went wrong */
#ifndef NET_H
#define NET_H
int net_get(const char *host, const char *path, char *body, int size, int *status, char *moved, int msize, char *why, int wsize);
#endif
