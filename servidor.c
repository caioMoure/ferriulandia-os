/****************************************************************************************
 ** ISCTE-IUL: Trabalho prático 2d de Sistemas Operativos 2025/2026, Enunciado Versão 1
 **
 ** Author: Caio Costa Moure
 ** Nome do Módulo: servidor.c
 ** Descrição/Explicação do Módulo:
 ** Módulo Servidor da Parte 2d do projeto FerrIULândia. Implementa a inicialização,
 ** processamento e encerramento do servidor, utilizando MSG para comunicação,
 ** SHM para stocks/requests e SEM para sincronização das zonas críticas,
 ** incluindo o acesso à comissão externa da entidade CAFE.
 **
 ***************************************************************************************/

// #define SO_HIDE_DEBUG                // Uncomment this line to hide all @DEBUG statements
#include "common.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>

#ifndef MSGTYPE_LOGIN
#define MSGTYPE_LOGIN 1
#endif
#ifndef PROPOSAL
#define PROPOSAL 1
#endif
#ifndef ACCEPT
#define ACCEPT 2
#endif
#ifndef REJECT
#define REJECT 3
#endif
#ifndef TRANSACTION_CONCLUDED
#define TRANSACTION_CONCLUDED 4
#endif
#ifndef KEY_CAFE
#define KEY_CAFE 0xCAFE
#endif
#ifndef SEM_MUTEX_DB_STOCKS
#define SEM_MUTEX_DB_STOCKS 0
#endif
#ifndef SEM_MUTEX_DB_REQUESTS
#define SEM_MUTEX_DB_REQUESTS 1
#endif
#ifndef SEM_MUTEX_LOGFILE
#define SEM_MUTEX_LOGFILE 2
#endif
#ifndef SEM_SRV_DEDICADOS
#define SEM_SRV_DEDICADOS 3
#endif

#define PHASE_2A    1                   // If this is defined, then the application will run on Fase 2a
#define PHASE_2B    2                   // If this is defined, then the application will run on Fase 2b
#define PHASE_2C    3                   // If this is defined, then the application will run on Fase 2c
#define PHASE_2D    4                   // If this is defined, then the application will run on Fase 2d
#define CURRENT_TEST_PHASE  PHASE_2D    // Current test Phase

/** GLOBAL VARIABLES **/
int maxCapacity;                        // the value of the maximum capacity of the warehouse, as specified by the user
StockItem *stocks = NULL;               // the array of dairy material stocks
#if CURRENT_TEST_PHASE >= PHASE_2D
    int sizeStocks = MAX_STOCKS;        // the number of elements of the array of dairy material stocks (Fixed, not variable)
#else
    int sizeStocks = 0;                 // the number of elements of the array of dairy material stocks
#endif
FILE *fRequests = NULL;                 // handler of the file that holds the Client requests
Transaction clientRequest;              // the Client request
SessionRequest *requests = NULL;        // the array of requests to be handled by the application (with fixed size MAX_REQUESTS)
#if CURRENT_TEST_PHASE >= PHASE_2B
    int indexClientDB;                  // current index of the array of requests to be handled by the application
    #if CURRENT_TEST_PHASE >= PHASE_2C
        key_t ipcKey = INVALID;         // IPC_KEY to be used in all IPC elements
        MsgContent msgClientRequest;    // message to be exchanged between Client and Server
        int msgId = INVALID;            // IPC Message Queue (MSG) ID handler
        #if CURRENT_TEST_PHASE >= PHASE_2D
            int nrDedicatedServers = 0; // Number of dedicated servers (this variable only makes sense on process Servidor)
            int semId = INVALID;        // IPC Semaphore Array (SEM) ID handler
            int shmId = INVALID;        // IPC Shared Memory (SHM) ID handler
            SharedMem *shmPtr = NULL;   // Pointer to the Shared Memory

            int semIdCAFE = INVALID;    // IPC Semaphore Array (SEM) ID handler for entity CAFE
            int shmIdCAFE = INVALID;    // IPC Shared Memory (SHM) ID handler for entity CAFE
            int *pComissaoAtual = NULL; // Int defined by the external entity CAFE, holds the commission/tax (in euros) to be paid to this association, variable value
        #endif
    #endif
#endif

static int sem_op_retry(int id, unsigned short num, short op) {
    struct sembuf sb;
    sb.sem_num = num;
    sb.sem_op = op;
    sb.sem_flg = 0;
    int res;
    do {
        res = semop(id, &sb, 1);
    } while (res == -1 && errno == EINTR);
    return res;
}

static int sem_down_retry(int id, unsigned short num) {
    return sem_op_retry(id, num, -1);
}

static int sem_up_retry(int id, unsigned short num) {
    return sem_op_retry(id, num, 1);
}

/********************************************************************
 * Template: STUDENTS SHOULD NOT CHANGE ANYTHING IN THESE FUNCTIONS *
 ********************************************************************/
/**
 * @brief  Server process
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION.
 * @param  argc (I) number of Strings of the array argv
 * @param  argv (I) array of Strings with the arguments passed as commandline when invoking the program
 * @return SUCCESS(0) or ERROR (<> 0)
 */
int main(int argc, char *argv[]) {
    so_debug("< [@param(I) argc:%d, argv:%p]", argc, argv);
    s1_InitServer(argc, argv, &maxCapacity);
    s2_MainServer();
    so_error("Servidor", "Your program should NEVER have reached this point!");
    so_debug(">");
    return ERROR;
}

/**
 * @brief  s1_InitServer Read the description of task S1 on the assignment script.
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION.
 * @param  argc (I) number of Strings of the array argv
 * @param  argv (I) array of Strings with the arguments passed as commandline when invoking the program
 * @param  pmaxCapacity (O) the value of the maximum capacity of the warehouse, as specified by the user
 */
void s1_InitServer(int argc, char *argv[], int *pmaxCapacity) {
    so_debug("< [@param(I) argc:%d, argv:%p]", argc, argv);
    #if CURRENT_TEST_PHASE >= PHASE_2A
        s1_1_GetMaxCapacity(argc, argv, pmaxCapacity);
        FILE *fServerPid = NULL;
        s1_2_CreateFileServerPid(FILE_SERVERPID, &fServerPid);
        s1_3_WriteServerPid(fServerPid);
        #if CURRENT_TEST_PHASE >= PHASE_2B
            s1_4_CreateRequestsDB(&requests, MAX_REQUESTS);
            s1_5_TrapSignalsServer();
            #if CURRENT_TEST_PHASE >= PHASE_2C
                ipcKey = so_GenerateIpcKey();
                s1_6_CreateMsgQueue(ipcKey, &msgId);
                #if CURRENT_TEST_PHASE >= PHASE_2D
                    s1_7_CreateSemaphores(ipcKey, &semId);
                    s1_8_CreateSharedMemory(ipcKey, &shmId, &shmPtr, &stocks, &requests);
                #endif
            #endif
        #endif
    #endif
    so_debug("> [@param(O) *pmaxCapacity:%d]", *pmaxCapacity);
}

/**
 * @brief  s2_MainServer Read the description of task S2 on the assignment script.
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION.
 */
void s2_MainServer() {
    so_debug("<");
    #if CURRENT_TEST_PHASE >= PHASE_2A
        int dayLastIteration = -1;  // This holds the day of the month of the last iteration
        while (TRUE) {              // Ciclo 1
            s2_1_InitDailyStocks(&dayLastIteration, &stocks, &sizeStocks);
            #if CURRENT_TEST_PHASE < PHASE_2C
                s2_2_OpenFileRequests(FILE_REQUESTS, &fRequests);
                s2_3_ReadRequests(fRequests, stocks, sizeStocks);
            #else   // CURRENT_TEST_PHASE >= PHASE_2C
                s2_4_ReadClientRequest(msgId, &msgClientRequest);
                if (s2_3_2_IsValidRequest(msgClientRequest.msgData.t))
                    s2_3_3_ProcessRequest(msgClientRequest.msgData.t, stocks, sizeStocks, requests, MAX_REQUESTS);
            #endif
            sleep(10);              // Sleep for 10 seconds before doing the processing again
        }
    #endif
    so_debug(">");
}

/**
 * @brief  s2_1_InitDailyStocks Read the description of task S2.1 on the assignment script.
 * @param  pdayLastIteration (I/O) the date (day of month) of the last 10 min iteration
 * @param  pstocks (O) the new array of dairy material stocks, in case the date has changed
 * @param  psizeStocks (O) the new number of elements of the new array of dairy material stocks, in case the date has changed
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION
 */
void s2_1_InitDailyStocks(int *pdayLastIteration, StockItem **pstocks, int *psizeStocks) {
    so_debug("< [@param(I) *pdayLastIteration:%d]", *pdayLastIteration);
    #if CURRENT_TEST_PHASE < PHASE_2D
        if (s2_1_HasDateChangedSinceLastIteration(pdayLastIteration)) {
            FILE *fMaterials = NULL;
            s2_1_1_OpenFileMaterials(FILE_MATERIALS, &fMaterials);
            s2_1_2_ValidateMaxCapacity(fMaterials, maxCapacity, psizeStocks);
            s2_1_3_CreateStocks(sizeStocks, pstocks);
            s2_1_4_PopulateStocks(fMaterials, *pstocks, *psizeStocks);
        }
    #else   // CURRENT_TEST_PHASE >= PHASE_2D
        if (-1 == *pdayLastIteration) {
            *pdayLastIteration = 0;   // Set *pdayLastIteration to a value != INVALID
            FILE *fMaterials = NULL;
            s2_1_1_OpenFileMaterials(FILE_MATERIALS, &fMaterials);
            s2_1_2_ValidateMaxCapacity(fMaterials, maxCapacity, psizeStocks);
            s2_1_4_PopulateStocks(fMaterials, *pstocks, *psizeStocks);
        }
    #endif
    so_debug("> [@param(O) *pdayLastIteration:%d, *pstocks:%p, *psizeStocks:%d]", *pdayLastIteration, *pstocks, *psizeStocks);
}

/**
 * @brief  s2_3_ReadRequests Read the description of task S2.3 on the assignment script.
 * @param  fRequests (I) the opened handler of the file that holds the Client requests
 * @param  stocks (I) the array of dairy material stocks
 * @param  sizeStocks (I) the number of elements of the array of dairy material stocks
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION
 */
void s2_3_ReadRequests(FILE *fRequests, StockItem *stocks, int sizeStocks) {
    so_debug("< [@param(I) fRequests:%p, stocks:%p, sizeStocks:%d]", fRequests, stocks, sizeStocks);
    #if CURRENT_TEST_PHASE >= PHASE_2A
        while (s2_3_1_ReadRequest(fRequests, &clientRequest))   // Ciclo 2
            if (s2_3_2_IsValidRequest(clientRequest))
                s2_3_3_ProcessRequest(clientRequest, stocks, sizeStocks, requests, MAX_REQUESTS);
        s2_3_4_CleanRequests(fRequests, FILE_REQUESTS);
    #endif
    so_debug(">");
}

/**
 * @brief  s2_3_3_ProcessRequest Read the description of task S2.3.3 on the assignment script.
 * @param  clientRequest (I) the Client request (the amount field is not filled by the Client)
 * @param  stocks (I) the array of dairy material stocks
 * @param  sizeStocks (I) the number of elements of the array of dairy material stocks
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION
 */
void s2_3_3_ProcessRequest(Transaction clientRequest, StockItem *stocks, int sizeStocks, SessionRequest *requests, int sizeRequests) {
    so_debug("< [@param(I) clientRequest:[%s:%d:%c:%s:%f:%d:%d], stocks:%p, sizeStocks:%d, requests:%p, sizeRequests:%d]", clientRequest.material, clientRequest.quantity, clientRequest.type, clientRequest.customerName, clientRequest.amount, clientRequest.pidCliente, clientRequest.pidServidorDedicado, stocks, sizeStocks, requests, sizeRequests);
    #if CURRENT_TEST_PHASE < PHASE_2B
        int quantity;
        float amount;
        s2_3_3_2_ProcessRequest(clientRequest, stocks, sizeStocks, &quantity, &amount);
    #else   // CURRENT_TEST_PHASE >= PHASE_2B
        indexClientDB = s2_3_3_1_GetClientDBEntry(clientRequest, requests, sizeRequests);
        if (ERROR != indexClientDB) {
            int quantity;
            float amount;
            s2_3_3_2_ProcessRequest(clientRequest, stocks, sizeStocks, &quantity, &amount);
            s2_3_3_3_UpdateClientDB(quantity, amount, requests, indexClientDB);
            s2_3_3_4_CreateDedicatedServer(requests, indexClientDB);
            #if CURRENT_TEST_PHASE >= PHASE_2D
                ++nrDedicatedServers;
            #endif
        }
    #endif
    so_debug(">");
}

/**
 * @brief  s5_ShutdownServer Read the description of task S5 on the assignment script.
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION.
 */
void s5_ShutdownServer() {
    so_debug("<");
    #if CURRENT_TEST_PHASE >= PHASE_2B
        s5_1_RemoveFileServerPid(FILE_SERVERPID);
        #if CURRENT_TEST_PHASE >= PHASE_2C
            s5_2_TerminateAllDedicatedServers(requests, MAX_REQUESTS);
            #if CURRENT_TEST_PHASE >= PHASE_2D
                s5_3_WaitEndDedicatedServers(nrDedicatedServers);
            #endif
            s5_4_RemoveMsgQueue(msgId);
            #if CURRENT_TEST_PHASE >= PHASE_2D
                s5_5_RemoveIpcElements(shmId, semId);
            #endif
        #endif
        exit(SUCCESS);
    #endif
    so_debug(">");
}

/**
 * @brief  sd8_MainDedicatedServer Read the description of task SD8 on the assignment script.
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION.
 */
void sd8_MainDedicatedServer() {
    so_debug("<");
    #if CURRENT_TEST_PHASE >= PHASE_2B
        // sd8_InitDedicatedServer:
        #if CURRENT_TEST_PHASE < PHASE_2C
            sd8_1_ValidateClientFifo(clientRequest);             // Removed on Fase 2c
        #endif
        sd8_2_TrapSignalsDedicatedServer();
        #if CURRENT_TEST_PHASE >= PHASE_2D
            sd8_3_GetShmCAFE(KEY_CAFE, &shmIdCAFE, &pComissaoAtual);
            sd8_4_GetSemCAFE(KEY_CAFE, &semIdCAFE);
        #endif
        // sd9_ClientProcess:
        sd9_1_SleepRandomTime(1, MAX_WAIT);
        #if CURRENT_TEST_PHASE < PHASE_2C
            FILE *fClientFifo;                                   // Removed on Fase 2c
            sd9_2_OpenClientFifo(clientRequest, &fClientFifo);   // Removed on Fase 2c
            sd9_3_WriteResponse(fClientFifo, clientRequest);     // Removed on Fase 2c
        #else   // CURRENT_TEST_PHASE >= PHASE_2C
            sd9_4_SendProposal(msgId, requests, indexClientDB);
            sd9_5_ReceiveClientApproval(msgId, &msgClientRequest);
            sd9_6_CheckResponseAccepted(msgClientRequest, FILE_LOGFILE);
            sd9_7_CheckResponseRejected(msgClientRequest, stocks, sizeStocks);
            #if CURRENT_TEST_PHASE >= PHASE_2D
                sd9_8_getCommissionCAFE(semIdCAFE, pComissaoAtual);
            #endif
        #endif
        sd10_ShutdownDedicatedServer();
        so_error("Servidor Dedicado", "Your program should NEVER have reached this point!");
    #endif
    so_debug(">");
}

/**
 * @brief  sd10_ShutdownDedicatedServer Read the description of task SD10 on the assignment script.
 * STUDENTS SHOULD NOT CHANGE ANYTHING IN THIS FUNCTION.
 */
void sd10_ShutdownDedicatedServer() {
    so_debug("<");
    #if CURRENT_TEST_PHASE >= PHASE_2B
        sd10_1_FreeClientDBEntry(requests, indexClientDB);
        #if CURRENT_TEST_PHASE >= PHASE_2C
            sd10_2_SendTransactionConcluded(msgId, msgClientRequest);
        #endif
    #endif
    so_debug(">");
    exit(SUCCESS);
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
 * FASE 2A             *
 *************************************/
void s1_1_GetMaxCapacity(int argc, char *argv[], int *pmaxCapacity) {
    so_debug("< [@param(I) argc:%d, argv:%p]", argc, argv);

    if (argc != 2) {
        so_error("S1.1", "Número de argumentos inválido");
        exit(ERROR);
    }

    int val = 0;
    if (argv[1] == NULL || sscanf(argv[1], "%d", &val) != 1 || val <= 0) {
        so_error("S1.1", "Capacidade máxima deve ser um valor positivo");
        exit(ERROR);
    }

    *pmaxCapacity = val;
    so_success("S1.1", "%d", *pmaxCapacity);

    so_debug("> [@param(O) *pmaxCapacity:%d]", *pmaxCapacity);
}

void s1_2_CreateFileServerPid(char *filenameServerPid, FILE **pfServerPid) {
    so_debug("< [@param(I) filenameServerPid:%s]", filenameServerPid);

    *pfServerPid = fopen(filenameServerPid, "w");
    if (*pfServerPid == NULL) {
        so_error("S1.2", "Não foi possível criar o ficheiro");
        exit(ERROR);
    }
    so_success("S1.2", "");

    so_debug("> [@param(O) *pfServerPid:%p]", *pfServerPid);
}

void s1_3_WriteServerPid(FILE *fServerPid) {
    so_debug("< [@param(I) fServerPid:%p]", fServerPid);

    if (fServerPid == NULL || fprintf(fServerPid, "%d", getpid()) < 0) {
        so_error("S1.3", "Erro ao escrever o PID");
        exit(ERROR);
    }
    fclose(fServerPid);
    so_success("S1.3", "");

    so_debug(">");
}

int s2_1_HasDateChangedSinceLastIteration(int *pdayLastIteration) {
    so_debug("< [@param(I) *pdayLastIteration:%d]", *pdayLastIteration);
    int return_value = FALSE;

    if (pdayLastIteration != NULL) {
        time_t t = time(NULL);
        struct tm tm = *localtime(&t);
        if (tm.tm_mday != *pdayLastIteration) {
            *pdayLastIteration = tm.tm_mday;
            return_value = TRUE;
        }
    }

    so_debug("> [@return return_value:%d], [@param(O) *pdayLastIteration:%d]", return_value, *pdayLastIteration);
    return return_value;
}

void s2_1_1_OpenFileMaterials(char *filenameMaterials, FILE **pfMaterials) {
    so_debug("< [@param(I) filenameMaterials:%s]", filenameMaterials);

    *pfMaterials = fopen(filenameMaterials, "r");
    if (*pfMaterials == NULL) {
        so_error("S2.1.1", "Erro ao abrir ficheiro de materiais");
        exit(ERROR);
    }
    so_success("S2.1.1", "");

    so_debug("> [@param(O) *pfMaterials:%p]", *pfMaterials);
}

void s2_1_2_ValidateMaxCapacity(FILE *fMaterials, int maxCapacity, int *psizeStocks) {
    so_debug("< [@param(I) fMaterials:%p, maxCapacity:%i]", fMaterials, maxCapacity);

    if (fMaterials == NULL || psizeStocks == NULL) {
        so_error("S2.1.2", "Não consegue ler ficheiro materiais.txt");
        exit(ERROR);
    }

    char line[512];
    int sumMaxLimits = 0;
    int countMaterials = 0;

    rewind(fMaterials);
    while (fgets(line, sizeof(line), fMaterials) != NULL) {
        line[strcspn(line, "\r\n")] = 0;
        if (strlen(line) == 0)
            continue;

        char *p = line;
        int semicolonCount = 0;
        char *maxStockPart = NULL;

        while (*p) {
            if (*p == ';') {
                semicolonCount++;
                if (semicolonCount == 2) {
                    maxStockPart = p + 1;
                    break;
                }
            }
            p++;
        }

        if (maxStockPart != NULL && *maxStockPart != '\0')
            sumMaxLimits += atoi(maxStockPart);
        countMaterials++;
    }

    if (ferror(fMaterials)) {
        so_error("S2.1.2", "Não consegue ler ficheiro materiais.txt");
        exit(ERROR);
    }

    if (countMaterials > MAX_STOCKS) {
        so_error("S2.1.2", "Número de materiais excede MAX_STOCKS");
        exit(ERROR);
    }

    if (sumMaxLimits > maxCapacity) {
        so_error("S2.1.2", "Soma dos limites (%d) excede a capacidade (%d)", sumMaxLimits, maxCapacity);
        exit(ERROR);
    }

    *psizeStocks = countMaterials;
    so_success("S2.1.2", "%d", sumMaxLimits);

    so_debug("> [@param(O) *psizeStocks:%d]", *psizeStocks);
}

void s2_1_3_CreateStocks(int sizeStocks, StockItem **pstocks) {
    so_debug("< [@param(I) sizeStocks:%i, *pstocks:%p]", sizeStocks, *pstocks);

    if (pstocks == NULL) {
        so_error("S2.1.3", "Erro na alocação de memória para os stocks");
        exit(ERROR);
    }

    if (*pstocks != NULL) {
        free(*pstocks);
        *pstocks = NULL;
    }

    *pstocks = (StockItem *)malloc(sizeStocks * sizeof(StockItem));
    if (*pstocks == NULL) {
        so_error("S2.1.3", "Erro na alocação de memória para os stocks");
        exit(ERROR);
    }
    so_success("S2.1.3", "");

    so_debug("> [@param(O) *pstocks:%d]", *pstocks);
}

void s2_1_4_PopulateStocks(FILE *fMaterials, StockItem *stocks, int sizeStocks) {
    so_debug("< [@param(I) fMaterials:%p, stocks:%p, sizeStocks:%d]", fMaterials, stocks, sizeStocks);

    if (fMaterials == NULL || stocks == NULL) {
        so_error("S2.1.4", "Erro ao popular stocks");
        exit(ERROR);
    }

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_STOCKS) == -1) {
            so_error("S2.1.4", "Erro no semáforo de stocks");
        }
    #endif

    for (int j = 0; j < sizeStocks; j++) {
        stocks[j].material[0] = '\0';
        stocks[j].price = 0.0;
        stocks[j].maxStock = 0;
        stocks[j].stock = 0;
    }

    rewind(fMaterials);
    char line[512];
    int i = 0;

    while (fgets(line, sizeof(line), fMaterials) != NULL && i < sizeStocks) {
        line[strcspn(line, "\r\n")] = 0;
        if (strlen(line) == 0)
            continue;

        char *token = strtok(line, ";");
        if (token != NULL) {
            strncpy(stocks[i].material, token, sizeof(stocks[i].material) - 1);
            stocks[i].material[sizeof(stocks[i].material) - 1] = '\0';
        }

        token = strtok(NULL, ";");
        if (token != NULL)
            stocks[i].price = atof(token);
        else
            stocks[i].price = 0.0;

        token = strtok(NULL, ";");
        if (token != NULL)
            stocks[i].maxStock = atoi(token);
        else
            stocks[i].maxStock = 0;

        stocks[i].stock = 0;
        i++;
    }

    fclose(fMaterials);

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_STOCKS) == -1) {
            so_error("S2.1.4", "Erro no semáforo de stocks");
        }
    #endif

    so_success("S2.1.4", "");

    so_debug(">");
}

void s2_2_OpenFileRequests(char *filenameRequests, FILE **pfRequests) {
    so_debug("< [@param(I) filenameRequests:%s]", filenameRequests);

    *pfRequests = fopen(filenameRequests, "rb");
    if (*pfRequests == NULL) {
        so_error("S2.2", "Erro na abertura do ficheiro de pedidos");
        exit(ERROR);
    }
    so_success("S2.2", "");

    so_debug("> [@param(O) *pfRequests:%p]", *pfRequests);
}

int s2_3_1_ReadRequest(FILE *fRequests, Transaction *pclientRequest) {
    so_debug("< [@param(I) fRequests:%p]", fRequests);
    int return_value = FALSE;

    if (fRequests != NULL && pclientRequest != NULL) {
        size_t items_read = fread(pclientRequest, sizeof(Transaction), 1, fRequests);
        if (items_read == 1) {
            return_value = TRUE;
            so_success("S2.3.1", "%d", pclientRequest->pidCliente);
        } else if (!feof(fRequests)) {
            so_error("S2.3.1", "Erro na leitura do ficheiro de pedidos");
            exit(ERROR);
        }
    }

    so_debug("> [@return return_value:%d], [@param(O) *pclientRequest:[%s:%d:%c:%s:%f:%d:%d]]", return_value, pclientRequest->material, pclientRequest->quantity, pclientRequest->type, pclientRequest->customerName, pclientRequest->amount, pclientRequest->pidCliente, pclientRequest->pidServidorDedicado);
    return return_value;
}

int s2_3_2_IsValidRequest(Transaction clientRequest) {
    so_debug("< [@param(I) clientRequest:[%s:%d:%c:%s:%f:%d:%d]]", clientRequest.material, clientRequest.quantity, clientRequest.type, clientRequest.customerName, clientRequest.amount, clientRequest.pidCliente, clientRequest.pidServidorDedicado);
    int return_value = FALSE;

    if (clientRequest.quantity <= 0) {
        so_error("S2.3.2", "Quantidade invalida");
        so_debug("> [@return return_value:%d]", return_value);
        return return_value;
    }

    if (clientRequest.type != 'B' && clientRequest.type != 'S') {
        so_error("S2.3.2", "Tipo de transacao invalido");
        so_debug("> [@return return_value:%d]", return_value);
        return return_value;
    }

    int userExists = FALSE;
    FILE *fUsers = fopen(FILE_USERS, "r");
    if (fUsers != NULL) {
        char line[1024];
        while (fgets(line, sizeof(line), fUsers)) {
            if (strstr(line, clientRequest.customerName) != NULL) {
                userExists = TRUE;
                break;
            }
        }
        fclose(fUsers);
    }

    if (!userExists) {
        so_error("S2.3.2", "Utilizador inexistente");
        so_debug("> [@return return_value:%d]", return_value);
        return return_value;
    }

    int materialExists = FALSE;

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_STOCKS) == -1) {
            so_error("S2.3.2", "Erro no semáforo de stocks");
        }
    #endif

    for (int i = 0; i < sizeStocks; i++) {
        if (stocks[i].material[0] != '\0' && strcmp(clientRequest.material, stocks[i].material) == 0) {
            materialExists = TRUE;
            break;
        }
    }

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_STOCKS) == -1) {
            so_error("S2.3.2", "Erro no semáforo de stocks");
        }
    #endif

    if (!materialExists) {
        so_error("S2.3.2", "Material inexistente");
        so_debug("> [@return return_value:%d]", return_value);
        return return_value;
    }

    return_value = TRUE;
    so_success("S2.3.2", "");

    so_debug("> [@return return_value:%d]", return_value);
    return return_value;
}

void s2_3_3_2_ProcessRequest(Transaction clientRequest, StockItem *stocks, int sizeStocks, int *pquantity, float *pamount) {
    so_debug("< [@param(I) clientRequest:[%s:%d:%c:%s:%f:%d:%d], stocks:%p, sizeStocks:%d]", clientRequest.material, clientRequest.quantity, clientRequest.type, clientRequest.customerName, clientRequest.amount, clientRequest.pidCliente, clientRequest.pidServidorDedicado, stocks, sizeStocks);

    if (stocks == NULL || pquantity == NULL || pamount == NULL) {
        so_error("S2.3.3.2", "Erro no processamento do pedido");
        return;
    }

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_STOCKS) == -1) {
            so_error("S2.3.3.2", "Erro no semáforo de stocks");
        }
    #endif

    int idx = -1;
    for (int i = 0; i < sizeStocks; i++) {
        if (stocks[i].material[0] != '\0' && strcmp(clientRequest.material, stocks[i].material) == 0) {
            idx = i;
            break;
        }
    }

    if (idx != -1) {
        *pquantity = clientRequest.quantity;

        if (clientRequest.type == 'S') {
            if (stocks[idx].stock + *pquantity > stocks[idx].maxStock)
                *pquantity = stocks[idx].maxStock - stocks[idx].stock;
            stocks[idx].stock += *pquantity;
            *pamount = *pquantity * stocks[idx].price;
        } else if (clientRequest.type == 'B') {
            if (stocks[idx].stock - *pquantity < 0)
                *pquantity = stocks[idx].stock;
            stocks[idx].stock -= *pquantity;
            *pamount = *pquantity * stocks[idx].price * 1.3;
        }

        so_success("S2.3.3.2", "%d %d %.2f", stocks[idx].stock, *pquantity, *pamount);
    } else {
        *pquantity = 0;
        *pamount = 0.0;
    }

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_STOCKS) == -1)
            so_error("S2.3.3.2", "Erro no semáforo de stocks");
    #endif

    so_debug("> [@param(O) *pquantity:%d, *pamount:%f]", *pquantity, *pamount);
}

void s2_3_4_CleanRequests(FILE *fRequests, char *filenameRequests) {
    so_debug("< [@param(I) fRequests:%p, filenameRequests:%s]", fRequests, filenameRequests);

    if (fRequests != NULL)
        fclose(fRequests);

    FILE *fClean = fopen(filenameRequests, "wb");
    if (fClean == NULL) {
        so_error("S2.3.4", "Erro na limpeza do ficheiro de pedidos");
        exit(ERROR);
    }
    fclose(fClean);
    so_success("S2.3.4", "");

    so_debug(">");
}

#if CURRENT_TEST_PHASE >= PHASE_2B
/*************************************
 * FASE 2B             *
 *************************************/
void s1_4_CreateRequestsDB(SessionRequest **prequests, int sizeRequests) {
    so_debug("< [@param(I) prequests:%p, sizeRequests:%d]", prequests, sizeRequests);

    *prequests = (SessionRequest *)malloc(sizeRequests * sizeof(SessionRequest));
    if (*prequests == NULL) {
        so_error("S1.4", "");
        exit(ERROR);
    }
    for (int i = 0; i < sizeRequests; i++)
        (*prequests)[i].transaction.pidCliente = INVALID;
    so_success("S1.4", "");

    so_debug(">");
}

void s1_5_TrapSignalsServer() {
    so_debug("<");

    signal(SIGUSR1, s3_HandleSigUsr1);
    signal(SIGINT, s4_HandleCtrlC);
    signal(SIGCHLD, s6_HandleFinishedDedicatedServer);
    so_success("S1.5", "");

    so_debug(">");
}

int s2_3_3_1_GetClientDBEntry(Transaction clientRequest, SessionRequest *requests, int sizeRequests) {
    so_debug("< [@param(I) clientRequest:[%s:%d:%c:%s:%f:%d:%d], requests:%p, sizeRequests:%d]", clientRequest.material, clientRequest.quantity, clientRequest.type, clientRequest.customerName, clientRequest.amount, clientRequest.pidCliente, clientRequest.pidServidorDedicado, requests, sizeRequests);
    int return_value = ERROR;

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1) {
            so_error("S2.3.3.1", "");
        }
    #endif

    for (int i = 0; i < sizeRequests; i++) {
        if (requests[i].transaction.pidCliente == INVALID) {
            requests[i].transaction = clientRequest;
            return_value = i;
            so_success("S2.3.3.1", "");
            break;
        }
    }

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1)
            so_error("S2.3.3.1", "");
    #endif

    if (return_value == ERROR) {
        kill(clientRequest.pidCliente, SIGHUP);
        so_error("S2.3.3.1", "");
    }

    so_debug("> [@return return_value:%d]", return_value);
    return return_value;
}

void s2_3_3_3_UpdateClientDB(int quantity, float amount, SessionRequest *requests, int indexClientDB) {
    so_debug("< [@param(I) quantity:%d, amount:%f, requests:%p, indexClientDB:%d]", quantity, amount, requests, indexClientDB);

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1) {
            so_error("S2.3.3.3", "");
        }
    #endif

    requests[indexClientDB].transaction.quantity = quantity;
    requests[indexClientDB].transaction.amount = amount;
    so_success("S2.3.3.3", "");

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1)
            so_error("S2.3.3.3", "");
    #endif

    so_debug(">");
}

void s2_3_3_4_CreateDedicatedServer(SessionRequest *requests, int indexClientDB) {
    so_debug("< [@param(I) requests:%p, indexClientDB:%d]", requests, indexClientDB);

    pid_t pid = fork();
    if (pid == 0) {
        sd8_MainDedicatedServer();
        exit(SUCCESS);
    } else if (pid > 0) {
        #if CURRENT_TEST_PHASE >= PHASE_2D
            if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1) {
                so_error("S2.3.3.4", "");
            }
        #endif
        requests[indexClientDB].transaction.pidServidorDedicado = pid;
        #if CURRENT_TEST_PHASE >= PHASE_2D
            if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1)
                so_error("S2.3.3.4", "");
        #endif
        so_success("S2.3.3.4", "%d", pid);
    } else {
        so_error("S2.3.3.4", "");
    }

    so_debug(">");
}

void s3_HandleSigUsr1(int receivedSignal) {
    so_debug("< [@param(I) receivedSignal:%d]", receivedSignal);

    so_success("S3", "");

    so_debug(">");
}

void s4_HandleCtrlC(int receivedSignal) {
    so_debug("< [@param(I) receivedSignal:%d]", receivedSignal);

    so_success("S4", "");
    s5_ShutdownServer();

    so_debug(">");
}

void s5_1_RemoveFileServerPid(char *filenameServerPid) {
    so_debug("< [@param(I) filenameServerPid:%s]", filenameServerPid);

    unlink(filenameServerPid);
    so_success("S5.1", "");

    so_debug(">");
}

void s6_HandleFinishedDedicatedServer(int receivedSignal) {
    so_debug("< [@param(I) receivedSignal:%d]", receivedSignal);

    pid_t pid;
    while ((pid = waitpid(-1, NULL, WNOHANG)) > 0)
        s7_SolveDataProblem(pid, requests, MAX_REQUESTS);
    so_success("S6", "");

    so_debug(">");
}

void s7_SolveDataProblem(int pidServidorDedicado, SessionRequest *requests, int sizeRequests) {
    so_debug("< [@param(I) pidServidorDedicado:%d, requests:%p, sizeRequests:%d]", pidServidorDedicado, requests, sizeRequests);

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1) {
            so_error("S7", "");
        }
    #endif

    for (int i = 0; i < sizeRequests; i++) {
        if (requests[i].transaction.pidServidorDedicado == pidServidorDedicado) {
            requests[i].transaction.pidCliente = INVALID;
            requests[i].transaction.pidServidorDedicado = INVALID;
            so_success("S7", "");
            break;
        }
    }

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1)
            so_error("S7", "");
    #endif

    so_debug(">");
}

void sd8_1_ValidateClientFifo(Transaction clientRequest) {
    so_debug("< [@param(I) pidCliente:%d]", clientRequest.pidCliente);

    char name[128];
    sprintf(name, "%d.fifo", clientRequest.pidCliente);
    struct stat st;
    if (stat(name, &st) != 0) {
        so_error("SD8.1", "");
        exit(ERROR);
    }
    so_success("SD8.1", "");

    so_debug(">");
}

void sd8_2_TrapSignalsDedicatedServer() {
    so_debug("<");

    signal(SIGUSR2, sd11_HandleSigusr2);
    signal(SIGINT, SIG_IGN);
    so_success("SD8.2", "");

    so_debug(">");
}

void sd9_1_SleepRandomTime(int minTime, int maxTime) {
    so_debug("< [@param(I) minTime:%d, maxTime:%d]", minTime, maxTime);

    srand(getpid());
    sleep((rand() % (maxTime - minTime + 1)) + minTime);
    so_success("SD9.1", "");

    so_debug(">");
}

void sd9_2_OpenClientFifo(Transaction clientRequest, FILE **pfClientFifo) {
    so_debug("< [@param(I) pidCliente:%d]", clientRequest.pidCliente);

    char name[128];
    sprintf(name, "%d.fifo", clientRequest.pidCliente);
    *pfClientFifo = fopen(name, "wb");
    if (!*pfClientFifo) {
        so_error("SD9.2", "");
        exit(ERROR);
    }
    so_success("SD9.2", "");

    so_debug("> [*pfClientFifo:%p]", *pfClientFifo);
}

void sd9_3_WriteResponse(FILE *fClientFifo, Transaction clientRequest) {
    so_debug("< [@param fClientFifo:%p, clientRequest:[%s:%d:%c:%s:%f:%d:%d]]", fClientFifo, clientRequest.material, clientRequest.quantity, clientRequest.type, clientRequest.customerName, clientRequest.amount, clientRequest.pidCliente, clientRequest.pidServidorDedicado);

    fwrite(&clientRequest, sizeof(Transaction), 1, fClientFifo);
    fclose(fClientFifo);
    so_success("SD9.3", "");

    so_debug(">");
}

void sd10_1_FreeClientDBEntry(SessionRequest *requests, int indexClientDB) {
    so_debug("< [@param(I) requests:%p, indexClientDB:%d]", requests, indexClientDB);

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1) {
            so_error("SD10.1", "");
        } else {
    #endif
            requests[indexClientDB].transaction.pidCliente = INVALID;
            requests[indexClientDB].transaction.pidServidorDedicado = INVALID;
            so_success("SD10.1", "");
    #if CURRENT_TEST_PHASE >= PHASE_2D
            if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1)
                so_error("SD10.1", "");
        }
        if (semId != INVALID) sem_up_retry(semId, SEM_SRV_DEDICADOS);
    #endif

    so_debug(">");
}

void sd11_HandleSigusr2(int receivedSignal) {
    so_debug("< [@param(I) receivedSignal:%d]", receivedSignal);

    sd10_ShutdownDedicatedServer();
    so_success("SD11", "");

    so_debug(">");
}

#if CURRENT_TEST_PHASE >= PHASE_2C
/*************************************
 * FASE 2C             *
 *************************************/
void s1_6_CreateMsgQueue(key_t ipcKey, int *pmsgId) {
    so_debug("< [@param(I) ipcKey:0x0%x]", ipcKey);

    *pmsgId = msgget(ipcKey, 0666);
    if (*pmsgId != -1)
        msgctl(*pmsgId, IPC_RMID, NULL);
    *pmsgId = msgget(ipcKey, IPC_CREAT | 0666);
    if (*pmsgId == -1) {
        so_error("S1.6", "Erro ao criar a MSG");
        exit(ERROR);
    }
    so_success("S1.6", "");

    so_debug("> [@param(O) *pmsgId:%d]", *pmsgId);
}

void s2_4_ReadClientRequest(int msgId, MsgContent *pmsgClientRequest) {
    so_debug("< [@param(I) msgId:%d]", msgId);

    int res;
    do {
        res = msgrcv(msgId, pmsgClientRequest, sizeof(MsgContent) - sizeof(long), MSGTYPE_LOGIN, 0);
    } while (res == -1 && errno == EINTR);

    if (res == -1)
        so_error("S2.4", "Erro ao ler a mensagem do Cliente");
    else
        so_success("S2.4", "%d", pmsgClientRequest->msgData.t.pidCliente);

    so_debug("> [@param(O) *pmsgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d]]", pmsgClientRequest->msgType, pmsgClientRequest->msgData.status, pmsgClientRequest->msgData.t.material, pmsgClientRequest->msgData.t.quantity, pmsgClientRequest->msgData.t.type, pmsgClientRequest->msgData.t.customerName, pmsgClientRequest->msgData.t.amount, pmsgClientRequest->msgData.t.pidCliente, pmsgClientRequest->msgData.t.pidServidorDedicado);
}

void s5_2_TerminateAllDedicatedServers(SessionRequest *requests, int sizeRequests) {
    so_debug("< [@param(I) requests:%p, sizeRequests:%d]", requests, sizeRequests);

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1) {
            so_error("S5.2", "");
        }
    #endif

    if (requests != NULL) {
        for (int i = 0; i < sizeRequests; i++) {
            if (requests[i].transaction.pidServidorDedicado != INVALID && requests[i].transaction.pidServidorDedicado > 0)
                kill(requests[i].transaction.pidServidorDedicado, SIGUSR2);
        }
    }

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1)
            so_error("S5.2", "");
    #endif

    so_success("S5.2", "");

    so_debug(">");
}

void s5_4_RemoveMsgQueue(int msgId) {
    so_debug("< [@param msgId:%d]", msgId);

    if (msgctl(msgId, IPC_RMID, NULL) == -1)
        so_error("S5.4", "Erro ao remover a MSG");
    else
        so_success("S5.4", "");

    so_debug(">");
}

void sd9_4_SendProposal(int msgId, SessionRequest *requests, int indexClientDB) {
    so_debug("< [@param(I) msgId:%d, requests:%p, indexClientDB:%d]", msgId, requests, indexClientDB);

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1) {
            so_error("SD9.4", "Erro no semáforo de requests");
        }
    #endif

    requests[indexClientDB].transaction.pidServidorDedicado = getpid();
    MsgContent msg;
    msg.msgType = requests[indexClientDB].transaction.pidCliente;
    msg.msgData.status = PROPOSAL;
    msg.msgData.t = requests[indexClientDB].transaction;

    #if CURRENT_TEST_PHASE >= PHASE_2D
        if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_REQUESTS) == -1)
            so_error("SD9.4", "Erro no semáforo de requests");
    #endif

    if (msgsnd(msgId, &msg, sizeof(MsgContent) - sizeof(long), 0) == -1)
        so_error("SD9.4", "Erro ao enviar proposta via MSG");
    else
        so_success("SD9.4", "SD: Enviei proposta ao Cliente com PID %ld", msg.msgType);

    so_debug(">");
}

void sd9_5_ReceiveClientApproval(int msgId, MsgContent *pmsgClientRequest) {
    so_debug("< [@param(I) msgId:%d]", msgId);

    int res;
    do {
        res = msgrcv(msgId, pmsgClientRequest, sizeof(MsgContent) - sizeof(long), getpid(), 0);
    } while (res == -1 && errno == EINTR);

    if (res == -1) {
        so_error("SD9.5", "Erro ao receber aprovacao via MSG");
    } else {
        char *resp = (pmsgClientRequest->msgData.status == ACCEPT) ? "aceitou" : "recusou";
        so_success("SD9.5", "SD: O Cliente com PID %d %s a proposta", pmsgClientRequest->msgData.t.pidCliente, resp);
    }

    so_debug("> [@param(O) *pmsgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d]]", pmsgClientRequest->msgType, pmsgClientRequest->msgData.status, pmsgClientRequest->msgData.t.material, pmsgClientRequest->msgData.t.quantity, pmsgClientRequest->msgData.t.type, pmsgClientRequest->msgData.t.customerName, pmsgClientRequest->msgData.t.amount, pmsgClientRequest->msgData.t.pidCliente, pmsgClientRequest->msgData.t.pidServidorDedicado);
}

void sd9_6_CheckResponseAccepted(MsgContent msgClientRequest, char *filenameLogfile) {
    so_debug("< [@param(I) msgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d], filenameLogfile:%s]", msgClientRequest.msgType, msgClientRequest.msgData.status, msgClientRequest.msgData.t.material, msgClientRequest.msgData.t.quantity, msgClientRequest.msgData.t.type, msgClientRequest.msgData.t.customerName, msgClientRequest.msgData.t.amount, msgClientRequest.msgData.t.pidCliente, msgClientRequest.msgData.t.pidServidorDedicado, filenameLogfile);

    if (msgClientRequest.msgData.status == ACCEPT) {
        #if CURRENT_TEST_PHASE >= PHASE_2D
            if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_LOGFILE) == -1) {
                so_error("SD9.6", "Erro no semáforo do logfile");
            }
        #endif

        FILE *f = fopen(filenameLogfile, "ab");
        if (f == NULL) {
            so_error("SD9.6", "Erro ao abrir transactions.dat");
        } else {
            fwrite(&msgClientRequest.msgData.t, sizeof(Transaction), 1, f);
            fclose(f);
            so_success("SD9.6", "");
        }

        #if CURRENT_TEST_PHASE >= PHASE_2D
            if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_LOGFILE) == -1)
                so_error("SD9.6", "Erro no semáforo do logfile");
        #endif
    }

    so_debug(">");
}

void sd9_7_CheckResponseRejected(MsgContent msgClientRequest, StockItem *stocks, int sizeStocks) {
    so_debug("< [@param(I) msgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d], stocks:%p, sizeStocks:%d]", msgClientRequest.msgType, msgClientRequest.msgData.status, msgClientRequest.msgData.t.material, msgClientRequest.msgData.t.quantity, msgClientRequest.msgData.t.type, msgClientRequest.msgData.t.customerName, msgClientRequest.msgData.t.amount, msgClientRequest.msgData.t.pidCliente, msgClientRequest.msgData.t.pidServidorDedicado, stocks, sizeStocks);

    if (msgClientRequest.msgData.status == REJECT) {
        #if CURRENT_TEST_PHASE >= PHASE_2D
            if (semId != INVALID && sem_down_retry(semId, SEM_MUTEX_DB_STOCKS) == -1) {
                so_error("SD9.7", "Erro no semáforo de stocks");
            }
        #endif

        for (int i = 0; i < sizeStocks; i++) {
            if (stocks[i].material[0] != '\0' && strcmp(stocks[i].material, msgClientRequest.msgData.t.material) == 0) {
                if (msgClientRequest.msgData.t.type == 'S')
                    stocks[i].stock -= msgClientRequest.msgData.t.quantity;
                else if (msgClientRequest.msgData.t.type == 'B')
                    stocks[i].stock += msgClientRequest.msgData.t.quantity;
                break;
            }
        }

        #if CURRENT_TEST_PHASE >= PHASE_2D
            if (semId != INVALID && sem_up_retry(semId, SEM_MUTEX_DB_STOCKS) == -1)
                so_error("SD9.7", "Erro no semáforo de stocks");
        #endif

        so_success("SD9.7", "");
    }

    so_debug(">");
}

void sd10_2_SendTransactionConcluded(int msgId, MsgContent msgClientRequest) {
    so_debug("< [@param(I) msgId:%d, msgClientRequest:[%ld:%d:%s:%d:%c:%s:%f:%d:%d]]", msgId, msgClientRequest.msgType, msgClientRequest.msgData.status, msgClientRequest.msgData.t.material, msgClientRequest.msgData.t.quantity, msgClientRequest.msgData.t.type, msgClientRequest.msgData.t.customerName, msgClientRequest.msgData.t.amount, msgClientRequest.msgData.t.pidCliente, msgClientRequest.msgData.t.pidServidorDedicado);

    MsgContent msg;
    msg.msgType = msgClientRequest.msgData.t.pidCliente;
    msg.msgData.status = TRANSACTION_CONCLUDED;
    msg.msgData.t = msgClientRequest.msgData.t;

    if (msgsnd(msgId, &msg, sizeof(MsgContent) - sizeof(long), 0) == -1)
        so_error("SD10.2", "Erro ao enviar conclusão ao cliente");
    else
        so_success("SD10.2", "");

    so_debug(">");
}

#if CURRENT_TEST_PHASE >= PHASE_2D
/*************************************
 * FASE 2D             *
 *************************************/
void s1_7_CreateSemaphores(key_t ipcKey, int *psemId) {
    so_debug("< [@param(I) ipcKey:0x0%x]", ipcKey);

    *psemId = semget(ipcKey, 4, 0666);
    if (*psemId != -1)
        semctl(*psemId, 0, IPC_RMID);

    *psemId = semget(ipcKey, 4, IPC_CREAT | IPC_EXCL | 0666);
    if (*psemId == -1) {
        so_error("S1.7", "Erro ao criar SEM");
        exit(ERROR);
    }

    if (semctl(*psemId, SEM_MUTEX_DB_STOCKS, SETVAL, 1) == -1 ||
        semctl(*psemId, SEM_MUTEX_DB_REQUESTS, SETVAL, 1) == -1 ||
        semctl(*psemId, SEM_MUTEX_LOGFILE, SETVAL, 1) == -1 ||
        semctl(*psemId, SEM_SRV_DEDICADOS, SETVAL, 0) == -1) {
        so_error("S1.7", "Erro ao inicializar SEM");
        exit(ERROR);
    }

    so_success("S1.7", "");

    so_debug("> [@param(O) *psemId:%d]", *psemId);
}

void s1_8_CreateSharedMemory(key_t ipcKey, int *pshmId, SharedMem **pshmPtr, StockItem **pstocks, SessionRequest **prequests) {
    so_debug("< [@param(I) ipcKey:0x0%x]", ipcKey);

    int created = FALSE;
    *pshmId = shmget(ipcKey, sizeof(SharedMem), IPC_CREAT | IPC_EXCL | 0666);
    if (*pshmId == -1) {
        if (errno == EEXIST) {
            *pshmId = shmget(ipcKey, sizeof(SharedMem), 0666);
            if (*pshmId == -1) {
                so_error("S1.8", "Erro ao obter SHM");
                exit(ERROR);
            }
        } else {
            so_error("S1.8", "Erro ao criar SHM");
            exit(ERROR);
        }
    } else {
        created = TRUE;
    }

    *pshmPtr = (SharedMem *)shmat(*pshmId, NULL, 0);
    if (*pshmPtr == (void *)-1) {
        so_error("S1.8", "Erro ao ligar SHM");
        exit(ERROR);
    }

    *pstocks = (*pshmPtr)->stocks;
    *prequests = (*pshmPtr)->requests;

    if (created) {
        for (int i = 0; i < MAX_REQUESTS; i++) {
            (*prequests)[i].transaction.pidCliente = INVALID;
            (*prequests)[i].transaction.pidServidorDedicado = INVALID;
        }
        for (int i = 0; i < MAX_STOCKS; i++) {
            (*pstocks)[i].material[0] = '\0';
            (*pstocks)[i].price = 0.0;
            (*pstocks)[i].maxStock = 0;
            (*pstocks)[i].stock = 0;
        }
    }

    so_success("S1.8", "");

    so_debug("> [@param(O) *pshmId:%d, *pshmPtr:%p, *pstocks:%p, *prequests:%p]", *pshmId, *pshmPtr, *pstocks, *prequests);
}

void s5_3_WaitEndDedicatedServers(int nrDedicatedServers) {
    so_debug("< [@param(I) nrDedicatedServers:%d]", nrDedicatedServers);

    for (int i = 0; i < nrDedicatedServers; i++) {
        if (semId != INVALID && sem_down_retry(semId, SEM_SRV_DEDICADOS) == -1) {
            so_error("S5.3", "Erro ao aguardar Servidores Dedicados");
        }
    }
    so_success("S5.3", "");

    so_debug(">");
}

void s5_5_RemoveIpcElements(int shmId, int semId) {
    so_debug("< [@param(I) shmId:%d, semId:%d]", shmId, semId);

    if (shmPtr != NULL && shmPtr != (void *)-1)
        shmdt(shmPtr);
    shmctl(shmId, IPC_RMID, NULL);
    semctl(semId, 0, IPC_RMID);
    so_success("S5.5", "Servidor: End Shutdown");

    so_debug(">");
}

void sd8_3_GetShmCAFE(key_t ipcKeyCAFE, int *pshmIdCAFE, int **ppComissaoAtual) {
    so_debug("< [@param(I) ipcKeyCAFE:0x0%x]", ipcKeyCAFE);

    *pshmIdCAFE = shmget(ipcKeyCAFE, sizeof(int), 0666);
    if (*pshmIdCAFE == -1) {
        so_error("SD8.3", "Erro ao obter SHM da CAFE");
        exit(ERROR);
    }

    *ppComissaoAtual = (int *)shmat(*pshmIdCAFE, NULL, 0);
    if (*ppComissaoAtual == (void *)-1) {
        so_error("SD8.3", "Erro ao ligar SHM da CAFE");
        exit(ERROR);
    }

    so_success("SD8.3", "");
 
    so_debug("> [@param(O) *pshmIdCAFE:%d, *ppComissaoAtual:%p]", *pshmIdCAFE, *ppComissaoAtual);
}

void sd8_4_GetSemCAFE(key_t ipcKeyCAFE, int *psemIdCAFE) {
    so_debug("< [@param(I) ipcKeyCAFE:0x0%x]", ipcKeyCAFE);

    *psemIdCAFE = semget(ipcKeyCAFE, 1, 0666);
    if (*psemIdCAFE == -1) {
        so_error("SD8.4", "Erro ao obter SEM da CAFE");
        exit(ERROR);
    }
    so_success("SD8.4", "");

    so_debug("> [@param(O) *psemIdCAFE:%d]", *psemIdCAFE);
}

void sd9_8_getCommissionCAFE(int semIdCAFE, int *pComissaoAtual) {
    so_debug("< [@param(I) semIdCAFE:%d, *pComissaoAtual:%d]", semIdCAFE, *pComissaoAtual);

    if (pComissaoAtual == NULL) {
        so_error("SD9.8", "Erro ao ler comissão CAFE");
        so_debug(">");
        return;
    }

    if (semIdCAFE != INVALID && sem_down_retry(semIdCAFE, 0) == -1) {
        so_error("SD9.8", "Erro no SEM da CAFE");
    }

    int comissao = *pComissaoAtual;

    if (semIdCAFE != INVALID && sem_up_retry(semIdCAFE, 0) == -1) {
        so_error("SD9.8", "Erro no SEM da CAFE");
    }

    so_success("SD9.8", "%d", comissao);

    so_debug(">");
}
#endif
#endif
#endif
#endif