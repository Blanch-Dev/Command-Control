#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

// The start of the message (E havent been used yet :/)
#define KEEPALIVE 'K'
#define RESPONSE 'R'
#define ERROR 'E'

// The mutex because the program send a keep alive
pthread_mutex_t keepAliveSafe = PTHREAD_MUTEX_INITIALIZER;

// Ugly hardcode variables, in a future Go will initialize them
int port = 2121;
char ip[] = "127.0.0.1";
int isAlive = 1;

// Arraylist kinda struct
typedef struct {
  char *data;
  size_t len; // Amount of elemnts used
  size_t cap; // Amount of places reserved
} ArrayListChar;

// Start the arraylist
int arrayListInit(ArrayListChar *alc, size_t start) {
  if (start == 0) {
    start = 32;
  }

  // Start the memory of the alc in 32
  alc->data = malloc(start);

  if (!alc->data) {
    return -1;
  }

  alc->len = 0;
  alc->cap = start;
  return 0;
}

// Add a char at the end of the arraylist
int arrayListPush(ArrayListChar *alc, char c) {
  // If there is no more len it duplicate the cap length
  if (alc->len == alc->cap) {
    size_t new_cap = alc->cap * 2;

    // Temporal pointer if it fails we can still use the data
    char *tmp = realloc(alc->data, new_cap);

    if (!tmp) {
      return -1;
    }

    alc->data = tmp;
    alc->cap = new_cap;
  }

  // Write the first free position and advance len
  alc->data[alc->len++] = c;
  return 0;
}

// Free the al memory
void arrayListFree(ArrayListChar *alc) {
  free(alc->data);
  alc->data = NULL;
  alc->len = 0;
  alc->cap = 0;
}

// The function to create a message and send it
void send_framed_message(int sockfd, char type, const char *content) {
  // It mutex in the rare case KEEPALIVE and a command are send together
  pthread_mutex_lock(&keepAliveSafe);
  uint32_t content_len = strlen(content);
  uint32_t total_len = content_len + 1;
  uint32_t len_network = htonl(total_len);

  // The amount of bytes of the message
  write(sockfd, &len_network, sizeof(len_network));
  // Type of message (K, R or E)
  write(sockfd, &type, 1);
  // The response
  write(sockfd, content, content_len);
  pthread_mutex_unlock(&keepAliveSafe);
}

// Thread that send a keep alive every 10 seconds
void *send_keep_alive(void *arg) {
  int lfd = (int)(intptr_t)arg;

  for (;;) {
    send_framed_message(lfd, KEEPALIVE, "");
    sleep(10);
  }
}

int main(int argc, char *argv[]) {
  struct sockaddr_in server;
  int lfd;
  char s_buff[100] = "";

  // Create the socket with TCP
  lfd = socket(AF_INET, SOCK_STREAM, 0);
  server.sin_family = AF_INET;
  server.sin_port = htons(port);
  server.sin_addr.s_addr = inet_addr(ip);

  if (lfd < 0) {
    perror("Error in the socket");
    return 1;
  }

  // Try to connect with the server
  if (connect(lfd, (struct sockaddr *)&server, sizeof server) < 0) {
    perror("Error in the connection");
  }

  // Start the keep alive loop
  pthread_t keepConnectionAlive;
  pthread_create(&keepConnectionAlive, NULL, send_keep_alive,
                 (void *)(intptr_t)lfd);
  pthread_detach(keepConnectionAlive);

  // Loop of commands
  for (;;) {
    uint32_t message_len;
    size_t all_get = 0;

    // Wait a server message
    while (all_get < sizeof(message_len)) {
      int n = read(lfd, (char *)&message_len + all_get,
                   sizeof(message_len) - all_get);
      if (n <= 0) {
        // server disconected
        return 1;
      }
      all_get += n;
    }

    // Take the len of the command send
    uint32_t len = ntohl(message_len);

    // Alloc the memory to store the crude message
    char *r_buff = malloc(len + 1);
    if (r_buff == NULL) {
      perror("malloc error");
      return 1;
    }

    // Take the message from the server
    all_get = 0;
    while (all_get < len) {
      int n = read(lfd, r_buff + all_get, len - all_get);
      // server disconected
      if (n <= 0) {
        return 1;
      }
      all_get += n;
    }

    // Add the end of the message for be used in the terminal
    r_buff[len] = '\0';

    // Not used right now
    char messageType = r_buff[0];

    // Copy all the r_buff but with a byte more to kick the messageType
    memcpy(r_buff, r_buff + 1, len - 1);

    // Make the command, i want to change it to put flags in it
    FILE *fp = popen(r_buff, "r");
    if (fp == NULL) {
      perror("popen failed");
      return 1;
    }

    // I create an dynamic array to store all the output of the command
    ArrayListChar alc;
    arrayListInit(&alc, 2048);
    char line[256];
    while (fgets(line, sizeof(line), fp) != NULL) {
      for (size_t i = 0; line[i] != '\0'; i++) {
        arrayListPush(&alc, line[i]);
      }
    }

    // Close statements
    pclose(fp);
    free(r_buff);

    // I push the end char
    arrayListPush(&alc, '\0');

    // Pass the arraylist to a real array to send it to the server
    char result_buf[alc.len];
    memcpy(result_buf, alc.data, alc.len);

    arrayListFree(&alc);

    // Send to server
    send_framed_message(lfd, RESPONSE, result_buf);
  }

  return 0;
}
