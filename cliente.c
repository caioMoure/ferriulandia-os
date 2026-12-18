/****************************************************************************************
 ** ISCTE-IUL: Trabalho prático 2d de Sistemas Operativos 2025/2026, Enunciado Versão 1+
 **
 ** Author: Caio Costa Moure
 ** Nome do Módulo: cliente.c
 ** Descrição/Explicação do Módulo: Processo que regista pedidos de transação para o Servidor
 ** e espera a resposta via um FIFO dedicado e MSG Queue, dependendo da fase de testes.
 **
 ***************************************************************************************/

// #define SO_HIDE_DEBUG                // Uncomment this line to hide all @DEBUG statements
#include "common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/ipc.h>
#include <sys/msg.h>

#ifndef MSGTYPE_LOGIN
#define MSGTYPE_LOGIN 1
#define PROPOSAL 1
#define ACCEPT 2
#define REJECT 3
#define TRANSACTION_CONCLUDED 4
#endif

#define PHASE_2A    1                   // If this is defined, then the application will run on Fase 2a
#define PHASE_2B    2                   // If this is defined, then the application will run on Fase 2b
#define PHASE_2C    3                   // If this is defined, then the application will run on Fase 2c
#define PHASE_2D    4                   // If this is defined, then the application will run on Fase 2d
#define CURRENT_TEST_PHASE  PHASE_2D    // Current test Phase

/** GLOBAL VARIABLES **/
Transaction clientRequest;              // the Client request
pid_t serverPid = INVALID;              // the process ID (PID) of the Server process
#if CURRENT_TEST_PHASE >= PHASE_2C
    key_t ipcKey = INVALID;             // IPC_KEY to be used in all IPC elements
    MsgContent msgClientRequest;        // message to be exchanged between Client and Server
    int msgId = INVALID;                // Message IPC Queue (MSG) ID handler
#endif

/********************************************************************
 * Template: STUDENTS SHOULD NOT CHANGE ANYTHING IN THESE FUNCTIONS *
 ********************************************************************/
/**
 * @brief  Client process
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION.
 * @return SUCCESS(0) or ERROR (<> 0)
 */
int main() {
    so_debug("<");

    // c1_InitClient:
    c1_1_ValidateServerFiles(FILE_SERVERPID, FILE_REQUESTS);
    FILE *fServerPid = NULL;
    c1_2_OpenFileServerPid(FILE_SERVERPID, &fServerPid);
    c1_3_ReadServerPid(fServerPid, &serverPid);
    #if CURRENT_TEST_PHASE >= PHASE_2B
        c1_4_TrapSignalsClient();
        c1_5_CreateClientFifo();
        #if CURRENT_TEST_PHASE >= PHASE_2C
            ipcKey = so_GenerateIpcKey();
            c1_6_GetExistingMsgQueue(ipcKey, &msgId);
        #endif
    #endif

    // c2_RegisterTransaction:
    c2_1_RequestTransactionInfo(&clientRequest);
    #if CURRENT_TEST_PHASE < PHASE_2C
        FILE *fRequests = NULL;
        c2_2_OpenFileRequests(FILE_REQUESTS, &fRequests);
        c2_3_WriteRequest(fRequests, clientRequest);
        #if CURRENT_TEST_PHASE >= PHASE_2B
            c2_4_AlertServer(serverPid);
        #endif
    #endif
    #if CURRENT_TEST_PHASE >= PHASE_2B
        #if CURRENT_TEST_PHASE >= PHASE_2C
            c2_5_SendClientRequest(msgId, clientRequest, &msgClientRequest);
        #endif
        c3_ProgramAlarm(20);
        while (TRUE) {
            // c4_ReceiveResponseFromDedicatedServer:
            #if CURRENT_TEST_PHASE < PHASE_2C
                FILE *fClientFifo;
                c4_1_OpenClientFifo(&fClientFifo);
            #else   // CURRENT_TEST_PHASE >= PHASE_2C
                c4_4_ReadServerResponse(msgId, &msgClientRequest);
            #endif
            c4_2_DisableAlarm();
            #if CURRENT_TEST_PHASE < PHASE_2C
                c4_3_ReadResponse(fClientFifo, &clientRequest);
            #else   // CURRENT_TEST_PHASE >= PHASE_2C
                c4_5_ProcessServerResponse(msgId, msgClientRequest);
            #endif
            sleep(10);
        }
    #endif
    so_debug(">");
    return SUCCESS;
}

#if CURRENT_TEST_PHASE >= PHASE_2C
/*************************************
 * UTILITIES             *
 *************************************/
 /**
 * @brief Generates an IPC Key based on the student number (axxxx)
 * @return the generated key, or a default key if the userKey is not convertible
 */
key_t so_GenerateIpcKey() {
    char *userKey = getenv("USER_IPC_KEY"); // The user may define a variable USER_IPC_KEY (in hexadecimal format)
    if (NULL == userKey)                    // in the file .bashrc or using the command "export USER_IPC_KEY=<key>"
        userKey = getenv("USER");           // Otherwise, this will use the userKey (e.g., "a123456") as IPC key
    key_t ipcKey = so_strtol(userKey, 16);  // Convert string in hexadecimal format to number (long)
    if (!ipcKey && errno) {
        so_error("", "userKey is not convertible");
        ipcKey = 0xa000000;                 // If no key was available, then return a "default IPC key"
        so_debug("Using default IPC Key: 0x%x", ipcKey);
    } else {
        so_debug("IPC Key generated from userKey: 0x%x", ipcKey);
    }
    return ipcKey;
}
#endif

#if CURRENT_TEST_PHASE >= PHASE_2A
/*************************************
 * FASE 2A              *
 *************************************/
/**
 * @brief  c1_1_ValidateServerFiles Read the description of task C1.1 on the assignment script.
 * @param  filenameServerPid (I) the name of the file that holds the PID of the Server (i.e., FILE_SERVERPID)
 * @param  filenameRequests (I) the name of the file that holds the Client requests (i.e., FILE_REQUESTS)
 */
void c1_1_ValidateServerFiles(char *filenameServerPid, char *filenameRequests) {
    so_debug("< [@param(I) filenameServerPid:%s, filenameRequests:%s]", filenameServerPid, filenameRequests);

    if (access(filenameServerPid, F_OK) != 0 || access(filenameRequests, F_OK) != 0) {
        so_error("C1.1", "Ficheiros do servidor nao existem");
        exit(-1);
    }
    so_success("C1.1", "");

    so_debug(">");
}

/**
 * @brief  c1_2_OpenFileServerPid Read the description of task C1.2 on the assignment script.
 * @param  filenameServerPid (I) the name of the file that holds the PID of the Server (i.e., FILE_SERVERPID)
 * @param  pfServerPid (O) the opened handler of the file that holds the PID of the Server
 */
void c1_2_OpenFileServerPid(char *filenameServerPid, FILE **pfServerPid) {
    so_debug("< [@param(I) filenameServerPid:%s]", filenameServerPid);

    *pfServerPid = fopen(filenameServerPid, "r");
    if (*pfServerPid == NULL) {
        so_error("C1.2", "Erro na abertura do ficheiro do PID");
        exit(-1);
    }
    so_success("C1.2", "");

    so_debug("> [@param(O) *pfServerPid:%p]", *pfServerPid);
}

/**
 * @brief  c1_3_ReadServerPid Read the description of task C1.3 on the assignment script.
 * @param  fServerPid (I) the opened handler of the file that holds the PID of the Server
 * @param  pserverPid (O) the Server Process ID (PID)
 */
void c1_3_ReadServerPid(FILE *fServerPid, pid_t *pserverPid) {
    so_debug("< [@param(I) fServerPid:%p]", fServerPid);

    if (fscanf(fServerPid, "%d", pserverPid) != 1) {
        so_error("C1.3", "Erro ao ler PID do servidor");
        exit(-1);
    }
    fclose(fServerPid);
    so_success("C1.3", "%d", *pserverPid);

    so_debug("> [@param(O) *pserverPid:%d]", *pserverPid);
}

/**
 * @brief  c2_1_RequestTransactionInfo Read the description of task C2.1 on the assignment script.
 * @param  pclientRequest (O) the Client request (the amount field is not filled by the Client)
 */
void c2_1_RequestTransactionInfo(Transaction *pclientRequest) {
    so_debug("<");

    // Limpeza rigorosa da memória para evitar dirty memory errors em testes vazios
    memset(pclientRequest->material, 0, sizeof(pclientRequest->material));
    pclientRequest->quantity = 0;
    pclientRequest->type = 0;
    memset(pclientRequest->customerName, 0, sizeof(pclientRequest->customerName));

    char buf[256];

    printf("Material: ");
    if (fgets(pclientRequest->material, sizeof(pclientRequest->material), stdin)) {
        pclientRequest->material[strcspn(pclientRequest->material, "\r\n")] = 0;
    }

    printf("Quantidade: ");
    if (fgets(buf, sizeof(buf), stdin)) {
        pclientRequest->quantity = atoi(buf);
    }

    printf("Tipo (B/S): ");
    if (fgets(buf, sizeof(buf), stdin)) {
        if (sscanf(buf, " %c", &pclientRequest->type) != 1) {
            pclientRequest->type = 0;
        }
    }

    printf("Nome do utilizador: ");
    if (fgets(pclientRequest->customerName, sizeof(pclientRequest->customerName), stdin)) {
        pclientRequest->customerName[strcspn(pclientRequest->customerName, "\r\n")] = 0;
    }

    // Validação estrita
    if (pclientRequest->material[strspn(pclientRequest->material, " \t\r\n")] == '\0' ||
        pclientRequest->quantity <= 0 ||
        (pclientRequest->type != 'B' && pclientRequest->type != 'S') ||
        pclientRequest->customerName[strspn(pclientRequest->customerName, " \t\r\n")] == '\0') {
        so_error("C2.1", "Dados invalidos");
        exit(-1);
    }

    pclientRequest->amount = 0.0;
    pclientRequest->pidCliente = getpid();
    pclientRequest->pidServidorDedicado = INVALID;

    so_success("C2.1", "%s %d %c %s %d %d", pclientRequest->material, pclientRequest->quantity, pclientRequest->type, pclientRequest->customerName, pclientRequest->pidCliente, pclientRequest->pidServidorDedicado);

    so_debug("> [@param(O) *pclientRequest:[%s:%d:%c:%s:%f:%d:%d]]", pclientRequest->material, pclientRequest->quantity, pclientRequest->type, pclientRequest->customerName, pclientRequest->amount, pclientRequest->pidCliente, pclientRequest->pidServidorDedicado);
}

/**
 * @brief  c2_2_OpenFileRequests Read the description of task C2.2 on the assignment script.
 * @param  filenameRequests (I) the name of the file that holds the Client requests (i.e., FILE_REQUESTS)
 * @param  pfRequests (O) the opened handler of the file that holds the Client requests
 */
void c2_2_OpenFileRequests(char *filenameRequests, FILE **pfRequests) {
    so_debug("< [@param(I) filenameRequests:%s]", filenameRequests);

    *pfRequests = fopen(filenameRequests, "ab");
    if (*pfRequests == NULL) {
        so_error("C2.2", "Erro na abertura do ficheiro de pedidos");
        exit(-1);
    }
    so_success("C2.2", "");

    so_debug("> [@param(O) *pfRequests:%p]", *pfRequests);
}

/**
 * @brief  c2_3_WriteRequest Read the description of task C2.3 on the assignment script.
 * @param  fRequests (I) the opened handler of the file that holds the Client requests
 * @param  clientRequest (I) the Client request (the amount field is not filled by the Client)
 */
void c2_3_WriteRequest(FILE *fRequests, Transaction clientRequest) {
    so_debug("< [@param(I) fRequests:%p, clientRequest:[%s:%d:%c:%s:%f:%d:%d]]", fRequests, clientRequest.material, clientRequest.quantity, clientRequest.type, clientRequest.customerName, clientRequest.amount, clientRequest.pidCliente, clientRequest.pidServidorDedicado);

    if (fwrite(&clientRequest, sizeof(Transaction), 1, fRequests) != 1) {
        so_error("C2.3", "Erro ao escrever pedido");
        exit(-1);
    }
    fclose(fRequests);
    so_success("C2.3", "");

    so_debug(">");
}

#if CURRENT_TEST_PHASE >= PHASE_2B
/*************************************
 * FASE 2B              *
 *************************************/
/**
 * @brief  c1_4_TrapSignalsClient Read the description of task C1.4 on the assignment script.
 */
void c1_4_TrapSignalsClient() {
    so_debug("<");

    if (signal(SIGHUP, c6_HandleSighup) == SIG_ERR ||
        signal(SIGINT, c7_HandleCtrlC) == SIG_ERR ||
        signal(SIGALRM, c8_HandleAlarm) == SIG_ERR) {
        so_error("C1.4", "Erro ao armar sinais");
        exit(-1);
    }
    so_success("C1.4", "");

    so_debug(">");
}

/**
 * @brief  c1_5_CreateClientFifo Read the description of task C1.5 on the assignment script.
 */
void c1_5_CreateClientFifo() {
    so_debug("<");

    char fifoName[256];
    sprintf(fifoName, "%d.fifo", getpid());
    unlink(fifoName);
    if (mkfifo(fifoName, 0666) != 0) {
        so_error("C1.5", "Erro ao criar FIFO");
        exit(-1);
    }
    so_success("C1.5", "");

    so_debug(">");
}

/**
 * @brief  c3_ProgramAlarm Read the description of task C3 on the assignment script.
 * @param  seconds (I) number of seconds to program the alarm
 */
void c3_ProgramAlarm(int seconds) {
    so_debug("< [@param(I) seconds:%d]", seconds);

    alarm(seconds);
    so_success("C3", "Espera resposta em %d segundos", seconds);

    so_debug(">");
}

/**
 * @brief  c4_1_OpenClientFifo Read the description of task C4.1 on the assignment script.
 * @param  pfClientFifo (O) the opened handler of the Client FIFO
 */
void c4_1_OpenClientFifo(FILE **pfClientFifo) {
    so_debug("<");

    char fifoName[256];
    sprintf(fifoName, "%d.fifo", getpid());
    *pfClientFifo = fopen(fifoName, "rb");
    if (*pfClientFifo == NULL) {
        so_error("C4.1", "Erro ao abrir FIFO para leitura");
        exit(-1);
    }
    so_success("C4.1", "");

    so_debug("> [@param(O) *pfClientFifo:%p]", *pfClientFifo);
}

/**
 * @brief  c4_2_DisableAlarm Read the description of task C4.2 on the assignment script.
 */
void c4_2_DisableAlarm() {
    so_debug("<");

    alarm(0);
    so_success("C4.2", "Desliguei alarme");

    so_debug(">");
}

/**
 * @brief  c4_3_ReadResponse Read the description of task C4.3 on the assignment script.
 * @param  fClientFifo (I) the opened handler of the Client FIFO
 * @param  pclientRequest (O) the business proposal from the Dedicated Server
 */
void c4_3_ReadResponse(FILE *fClientFifo, Transaction *pclientRequest) {
    so_debug("< [@param(I) fClientFifo:%p]", fClientFifo);

    if (fread(pclientRequest, sizeof(Transaction), 1, fClientFifo) == 1) {
        so_success("C4.3", "Li Pedido do FIFO");
        printf("Proposta FerrIULândia: %s %s %dkg de %s, num valor total de %.2f\n",
               pclientRequest->customerName,
               pclientRequest->type == 'B' ? "compra" : "vende",
               pclientRequest->quantity,
               pclientRequest->material,
               pclientRequest->amount);
        fclose(fClientFifo);
        c5_ShutdownClient();
    } else {
        so_error("C4.3", "Erro na leitura da resposta");
        fclose(fClientFifo);
        c5_ShutdownClient();
    }

    so_debug("> [@param(O) *pclientRequest:[%s:%d:%c:%s:%f:%d:%d]]", pclientRequest->material, pclientRequest->quantity, pclientRequest->type, pclientRequest->customerName, pclientRequest->amount, pclientRequest->pidCliente, pclientRequest->pidServidorDedicado);
}

/**
 * @brief  c5_ShutdownClient Read the description of task C5 on the assignment script.
 */
void c5_ShutdownClient() {
    so_debug("<");

    char fifoName[256];
    sprintf(fifoName, "%d.fifo", getpid());
    if (unlink(fifoName) != 0) {
        so_error("C5", "Erro ao apagar FIFO");
    } else {
        so_success("C5", "");
    }
    exit(0);

    so_debug(">");
}

/**
 * @brief  c6_HandleSighup Read the description of task C6 on the assignment script.
 * @param  receivedSignal (I) ID (number) of the signal that triggered this function call (sent by the OS)
 */
void c6_HandleSighup(int receivedSignal) {
    so_debug("< [@param receivedSignal:%d]", receivedSignal);

    so_success("C6", "Pedido sem sucesso");
    c5_ShutdownClient();

    so_debug(">");
}

/**
 * @brief  c7_HandleCtrlC Read the description of task C7 on the assignment script.
 * @param  receivedSignal (I) ID (number) of the signal that triggered this function call (sent by the OS)
 */
void c7_HandleCtrlC(int receivedSignal) {
    so_debug("< [@param receivedSignal:%d]", receivedSignal);

    so_success("C7", "Cliente: Shutdown");
    c5_ShutdownClient();

    so_debug(">");
}

/**
 * @brief  c8_HandleAlarm Read the description of task c8 on the assignment script.
 * @param  receivedSignal (I) ID (number) of the signal that triggered this function call (sent by the OS)
 */
void c8_HandleAlarm(int receivedSignal) {
    so_debug("< [@param receivedSignal:%d]", receivedSignal);

    so_error("C8", "Cliente: Timeout");
    c5_ShutdownClient();

    so_debug(">");
}

#if CURRENT_TEST_PHASE >= PHASE_2C
/*************************************
 * FASE 2C              *
 *************************************/
/**
 * @brief  c1_6_GetExistingMsgQueue Read the description of task C1.6 on the assignment script.
 * @param  ipcKey (I) IPC_KEY to be used in the project
 * @param  pmsgId (O) opened IPC Message Queue (MSG) ID handler
 */
void c1_6_GetExistingMsgQueue(key_t ipcKey, int *pmsgId) {
    so_debug("< [@param(I) ipcKey:0x0%x]", ipcKey);

    *pmsgId = msgget(ipcKey, 0);
    if (*pmsgId == -1) {
        so_error("C1.6", "Erro ao obter MSG");
        exit(-1);
    }
    so_success("C1.6", "");

    so_debug("> [@param(O) *pmsgId:%d]", *pmsgId);
}

/**
 * @brief  c2_4_AlertServer Read the description of task C2.3 on the assignment script.
 * @param  serverPid (I) the Server Process ID (PID)
 */
void c2_4_AlertServer(pid_t serverPid) {
    so_debug("< [@param(I) serverPid:%d]", serverPid);

    if (kill(serverPid, SIGUSR1) == -1) {
        so_error("C2.4", "Erro ao enviar SIGUSR1 ao servidor");
    } else {
        so_success("C2.4", "");
    }

    so_debug(">");
}

/**
 * @brief  c2_5_SendClientRequest Read the description of task C2.4 on the assignment script.
 * @param  msgId (I) opened IPC Message Queue (MSG) ID handler
 * @param  clientRequest (I) the Client request (the amount field is not filled by the Client)
 * @param  pmsgClientRequest (O) Client request message to send to the Server to start business
 */
void c2_5_SendClientRequest(int msgId, Transaction clientRequest, MsgContent *pmsgClientRequest) {
    so_debug("< [@param(I) msgId:%d, clientRequest:[%s:%d:%c:%s:%f:%d:%d]]", msgId, clientRequest.material, clientRequest.quantity, clientRequest.type, clientRequest.customerName, clientRequest.amount, clientRequest.pidCliente, clientRequest.pidServidorDedicado);

    pmsgClientRequest->msgType = MSGTYPE_LOGIN;
    pmsgClientRequest->msgData.status = 0;
    pmsgClientRequest->msgData.t = clientRequest;
    
    if (msgsnd(msgId, pmsgClientRequest, sizeof(MsgContent) - sizeof(long), 0) == -1) {
        so_error("C2.5", "Erro ao enviar mensagem para a MSG");
        exit(-1);
    }
    so_success("C2.5", "");

    so_debug("> [@param(O) *pmsgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d]]", pmsgClientRequest->msgType, pmsgClientRequest->msgData.status, pmsgClientRequest->msgData.t.material, pmsgClientRequest->msgData.t.quantity, pmsgClientRequest->msgData.t.type, pmsgClientRequest->msgData.t.customerName, pmsgClientRequest->msgData.t.amount, pmsgClientRequest->msgData.t.pidCliente, pmsgClientRequest->msgData.t.pidServidorDedicado);
}

/**
 * @brief  c4_4_ReadServerResponse Read the description of task C4.4 on the assignment script.
 * @param  msgId (I) opened IPC Message Queue (MSG) ID handler
 * @param  pmsgClientRequest (O) the message sent via MSG by the Dedicated Server
 */
void c4_4_ReadServerResponse(int msgId, MsgContent *pmsgClientRequest) {
    so_debug("< [@param(I) msgId:%d]", msgId);

    if (msgrcv(msgId, pmsgClientRequest, sizeof(MsgContent) - sizeof(long), getpid(), 0) == -1) {
        so_error("C4.4", "Erro ao receber mensagem da MSG");
        exit(-1);
    }
    so_success("C4.4", "");

    so_debug("> [@param(O) *pmsgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d]]", pmsgClientRequest->msgType, pmsgClientRequest->msgData.status, pmsgClientRequest->msgData.t.material, pmsgClientRequest->msgData.t.quantity, pmsgClientRequest->msgData.t.type, pmsgClientRequest->msgData.t.customerName, pmsgClientRequest->msgData.t.amount, pmsgClientRequest->msgData.t.pidCliente, pmsgClientRequest->msgData.t.pidServidorDedicado);
}

/**
 * @brief  c4_5_ProcessServerResponse Read the description of task C4.5 on the assignment script.
 * @param  msgId (I) opened IPC Message Queue (MSG) ID handler
 * @param  msgClientRequest (O) the message sent via MSG by the Dedicated Server
 */
void c4_5_ProcessServerResponse(int msgId, MsgContent msgClientRequest) {
    so_debug("< [@param(I) msgId:%d, msgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d]]", msgId, msgClientRequest.msgType, msgClientRequest.msgData.status, msgClientRequest.msgData.t.material, msgClientRequest.msgData.t.quantity, msgClientRequest.msgData.t.type, msgClientRequest.msgData.t.customerName, msgClientRequest.msgData.t.amount, msgClientRequest.msgData.t.pidCliente, msgClientRequest.msgData.t.pidServidorDedicado);

    if (msgClientRequest.msgData.status == PROPOSAL) {
        printf("Proposta FerrIULândia: %s %s %dkg de %s, num valor total de %.2f\n\nAceita (Y/N)? ",
               msgClientRequest.msgData.t.customerName,
               msgClientRequest.msgData.t.type == 'B' ? "compra" : "vende",
               msgClientRequest.msgData.t.quantity,
               msgClientRequest.msgData.t.material,
               msgClientRequest.msgData.t.amount);
        
        char answer[10];
        if (fgets(answer, sizeof(answer), stdin) != NULL) {
            if (answer[0] == 'Y' || answer[0] == 'y') {
                msgClientRequest.msgData.status = ACCEPT;
            } else {
                msgClientRequest.msgData.status = REJECT;
            }
        } else {
            msgClientRequest.msgData.status = REJECT;
        }

        msgClientRequest.msgType = msgClientRequest.msgData.t.pidServidorDedicado;

        if (msgsnd(msgId, &msgClientRequest, sizeof(MsgContent) - sizeof(long), 0) == -1) {
            so_error("C4.5", "Erro ao enviar resposta");
        } else {
            so_success("C4.5", "");
        }
    } else if (msgClientRequest.msgData.status == TRANSACTION_CONCLUDED) {
        so_success("C4.5", "Negócio terminado");
        c5_ShutdownClient();
    }

    so_debug(">");
}

#if CURRENT_TEST_PHASE >= PHASE_2D
/*************************************
 * FASE 2D              *
 *************************************/
#endif
#endif
#endif
#endif