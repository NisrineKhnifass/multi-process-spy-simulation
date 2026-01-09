#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>           
#include <sys/stat.h>        
#include <mqueue.h>          
#include <errno.h>
#include <unistd.h>
#include <time.h>
#include <stdatomic.h>

#include "backend_shm.h"

#define MQ_NAME "/mq_spies"
#define MSG_BUFFER_SIZE 256

static void caesar_decipher(char *str, int shift) {
    for (int i = 0; str[i] != '\0'; i++) {
        char c = str[i];
        if (c >= 'a' && c <= 'z') {
            str[i] = ((c - 'a' - shift + 26) % 26) + 'a';
        } else if (c >= 'A' && c <= 'Z') {
            str[i] = ((c - 'A' - shift + 26) % 26) + 'A';
        }
    }
}



int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    shm_model_t *shm = shm_attach();
    if(!shm){
        return EXIT_FAILURE;
    } 

    struct mq_attr attr;
    mqd_t mq;
    attr.mq_flags = 0;
    attr.mq_curmsgs = 0;
    attr.mq_maxmsg = 10;
    attr.mq_msgsize = MSG_BUFFER_SIZE;

    mq = mq_open(MQ_NAME, O_CREAT | O_RDWR | O_NONBLOCK, 0644, &attr);
    if (mq == (mqd_t)-1) {
        perror("mq_open");
        shm_detach(shm);
        return EXIT_FAILURE;
    }

    char buffer[MSG_BUFFER_SIZE + 1];

    while(!atomic_load(&shm->shutdown_requested)) {
        
        ssize_t bytes_read = mq_receive(mq, buffer, MSG_BUFFER_SIZE, NULL);

        if(bytes_read >= 0){
            buffer[bytes_read] = '\0';
            
            /* Decrypt message using Caesar Cipher (-3) */
            caesar_decipher(buffer, 3);
            
            printf("Country received: %s\n", buffer);
            
            sem_wait(&shm->mutex);
            shm->statistics.messages_intercepted++;
            
            char log_msg[64];
            snprintf(log_msg, 64, "Enemy received: %.40s...", buffer);
            add_log_entry_nolock(shm, EVENT_ALERT, log_msg);
            
            sem_post(&shm->mutex);

        } else {
            if (errno == EAGAIN) {
                usleep(100000);
            } else {
                perror("mq_receive");
                break;
            }
        }
    }
    mq_close(mq);
    mq_unlink(MQ_NAME);
    shm_detach(shm);

    return EXIT_SUCCESS;
}
