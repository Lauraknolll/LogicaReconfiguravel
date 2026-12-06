--------------------Lab 7 - Interfaceamento NIO ETHERNET--------------------


GUILHERME DE SOUZA CARNEIRO GARCIA
LAURA KNOLL GARCIA DE OLIVEIRA


Este projeto implementa um servidor web HTTP/1.1 embarcado em um processador Nios II (Intel/Altera FPGA), utilizando o sistema operacional de tempo real MicroC/OS-II, a pilha TCP/IP NicheStack e a placa DE2. 

O sistema recebe mensagens de texto via requisições HTTP 'POST' enviadas por um navegador web, repassa os dados para um periférico de hardware customizado ('USER_HW') desenvolvido em VHDL e devolve o resultado processado de volta para a página web.

A pasta Snapshots tem as fotos do projeto, mostrando o seu correto funcionamento, e a pasta pag_html tem a página html que foi usada para o envio dos caracteres, junto com seu javascript que dita o seu funcionamento.


---Arquitetura do Sistema---

A parte do DHCP reaproveitada do projeto base disponibilizado na página do professor

No sistema, existem duas threads, a thread HttpRxTask que é a produtora/receptora e tem a maior prioridade e a thread HttpTxTask que é consumidora/transmissora e tem menor prioridade. Durante a execução a thread Tx chama OSQPend(HttpReqQ, ...) e fica dormindo porque a fila está vazia e a thread Rx configura o socket TCP, chama accept(...) e fica dormindo também porque ninguém se conectou. 

O servidor web se conecta no IP da placa e na porta 80 por meio do DHCP e envia uma mensagem em forma de requisição HTTP 'POST'. A placa de rede avisa a NicheStack, que acorda a thread Rx. A thread lê os bytes e extrai o texto do POST com o picohttpparser e trava para receber no máximo 100 caracteres. A RX então chama OSSemPend(HttpSlotSem, ...) para pegar o semáforo e preenche a variável req_atual com o socket e o texto que chegou e chama OSQPost(HttpReqQ, &req_atual) colocando o endereço da struct dentro da fila. Então a thread Rx chama o accept() e volta a dormir novamente enquanto não há novas conexões

Como agora há uma mensagem na fila, o MicroC/OS-II marca a thread Tx como pronta para rodar então ela acorda e pega o ponteiro de req_atual e começa a enviar letra por letra o valor para o USER_HW por meio da função IOWR. O USER_HW por sua vez, pega o caractere e soma 1, ou devolve 0 se o caractere for 0xF7. Depois de enviar todos os caracteres da mensagem e receber todas as respostas do USER_HW, a Tx monta o HTTP/1.1 200 OK e envia de volta pelo send() fechando o socket em seguida. Depois disso a Tx libera o semáforo OSSemPost(HttpSlotSem) e volta a dormir. 

O servidor web recebe a resposta e a exibe na página. 

O uso do semáforo binário é importante porque ele garante a exclusão mútua, para que as threads não mexam naquela região de memória ao mesmo tempo. 

[ Navegador Web (PC) ]
        │  HTTP POST (texto até 100 chars)
        ▼
[ Thread RX (HttpRxTask) ]  ──(OSQPost)──► [ Fila: HttpReqQ ]
        ▲                                         │
        │ (OSSemPost)                             ▼ (OSQPend)
[ Semáforo: HttpSlotSem ] ◄──(libera)── [ Thread TX (HttpTxTask) ]
                                                  │  ▲
                                      IOWR (char) │  │ IORD (char + 1)
                                                  ▼  │
                                          [ Hardware: USER_HW ]