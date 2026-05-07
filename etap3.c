#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <ctype.h>

#define MAX_EVENTS 10
#define BUFFER_SIZE 1024

// Tablica z nazwami państw elektorów [cite: 10-16]
const char *elector_names[] = {
    "", "Moguncja", "Trewir", "Kolonia", "Czechy", "Palatynat", "Saksonia", "Brandenburgia"
};

// Struktura przechowująca stan każdego połączenia
typedef struct {
    int fd;
    int elector_id; // 0 jeśli jeszcze niezaidentyfikowany, 1-7 po identyfikacji 
} client_state_t;

// Globalne tablice do zarządzania stanem głosowania i obecnością
int elector_fds[8];    // Przechowuje fd dla każdego elektora (0-7), 0 oznacza brak połączenia 
int election_votes[8]; // Przechowuje oddany głos (1-3) dla każdego elektora 

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Użycie: %s <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Inicjalizacja tablic
    memset(elector_fds, 0, sizeof(elector_fds));
    memset(election_votes, 0, sizeof(election_votes));

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = INADDR_ANY,
        .sin_port = htons(atoi(argv[1]))
    };

    bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr));
    listen(server_fd, 10);

    int epoll_fd = epoll_create1(0);
    struct epoll_event event, events[MAX_EVENTS];
    
    event.events = EPOLLIN;
    // Ważne: w data.ptr przechowujemy strukturę stanu, by wiedzieć kim jest klient
    client_state_t *server_state = malloc(sizeof(client_state_t));
    server_state->fd = server_fd;
    server_state->elector_id = -1; // -1 oznacza gniazdo nasłuchujące
    event.data.ptr = server_state;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event);

    printf("Serwer wyborczy uruchomiony...\n");

    while (1) {
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        for (int i = 0; i < nfds; i++) {
            client_state_t *curr_state = (client_state_t *)events[i].data.ptr;

            // NOWE POŁĄCZENIE [cite: 23, 25]
            if (curr_state->fd == server_fd) {
                int client_fd = accept(server_fd, NULL, NULL);
                client_state_t *new_client = malloc(sizeof(client_state_t));
                new_client->fd = client_fd;
                new_client->elector_id = 0; // Czeka na identyfikację 

                event.events = EPOLLIN;
                event.data.ptr = new_client;
                epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &event);
            } 
            // OBSŁUGA DANYCH OD KLIENTA
            else {
                char buf[BUFFER_SIZE];
                ssize_t n = recv(curr_state->fd, buf, sizeof(buf) - 1, 0);

                // ROZŁĄCZENIE [cite: 27, 39]
                if (n <= 0) {
                    if (curr_state->elector_id > 0) elector_fds[curr_state->elector_id] = 0;
                    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, curr_state->fd, NULL);
                    close(curr_state->fd);
                    free(curr_state);
                    continue;
                }

                buf[n] = '\0';
                for (int j = 0; j < n; j++) {
                    char c = buf[j];
                    if (isspace(c)) continue; // Ignoruj białe znaki (np. nową linię z netcata)

                    // KROK 1: Identyfikacja elektora 
                    if (curr_state->elector_id == 0) {
                        int id = c - '0';
                        if (id >= 1 && id <= 7) {
                            // Sprawdź czy ten elektor już jest połączony 
                            if (elector_fds[id] != 0) {
                                close(curr_state->fd); // Już zajęte - rozłącz 
                                break; 
                            }
                            curr_state->elector_id = id;
                            elector_fds[id] = curr_state->fd;
                            
                            char msg[100];
                            sprintf(msg, "Welcome, elector of %s!\n", elector_names[id]); [cite: 36]
                            send(curr_state->fd, msg, strlen(msg), 0);
                        } else {
                            // Błędny znak identyfikacji - rozłącz 
                            close(curr_state->fd);
                            break;
                        }
                    } 
                    // KROK 2: Głosowanie 
                    else {
                        int vote = c - '0';
                        if (vote >= 1 && vote <= 3) {
                            election_votes[curr_state->elector_id] = vote; // Nadpisuje poprzedni głos 
                            printf("Elektor %s zagłosował na kandydata %d\n", elector_names[curr_state->elector_id], vote);
                        }
                        // Inne znaki są ignorowane 
                    }
                }
            }
        }
    }
    return 0;
}