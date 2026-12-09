/******************************************************************************
* Copyright (c) 2006 Altera Corporation, San Jose, California, USA.           *
* All rights reserved. All use of this software and documentation is          *
* subject to the License Agreement located at the end of this file below.     *
*******************************************************************************
* Date - October 24, 2006                                                     *
* Module - simple_socket_server.c                                             *
*                                                                             *
******************************************************************************/
 
/******************************************************************************
 * Simple Socket Server (SSS) example. 
 * 
 * This example demonstrates the use of MicroC/OS-II running on NIOS II.       
 * In addition it is to serve as a good starting point for designs using       
 * MicroC/OS-II and Altera NicheStack TCP/IP Stack - NIOS II Edition.                                          
 *                                                                             
 * -Known Issues                                                             
 *     None.   
 *      
 * Please refer to the Altera NicheStack Tutorial documentation for details on this 
 * software example, as well as details on how to configure the NicheStack TCP/IP 
 * networking stack and MicroC/OS-II Real-Time Operating System.  
 */
 
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* MicroC/OS-II definitions */
#include "includes.h"

/* Simple Socket Server definitions */
#include "simple_socket_server.h"                                                                    
#include "alt_error_handler.h"

/* Nichestack definitions */
#include "ipport.h"
#include "tcpport.h"
#include <io.h>
#include <fcntl.h>
//#include "BASICTYP.h"
#include "system.h"
#include "basic_io.h"

#include "picohttpparser.h"
#include "LCD.h"
#include "altera_avalon_pio_regs.h"

#ifndef USER_HW_BASE
#define USER_HW_BASE USER_HW_0_BASE
#endif

/*
 * Global handles (pointers) to our MicroC/OS-II resources. All of resources 
 * beginning with "SSS" are declared and created in this file.
 */

/*
 * This SSSLEDCommandQ MicroC/OS-II message queue will be used to communicate 
 * between the simple socket server task and Nios Development Board LED control 
 * tasks.
 *
 * Handle to our MicroC/OS-II Command Queue and variable definitions related to 
 * the Q for sending commands received on the TCP-IP socket from the 
 * SSSSimpleSocketServerTask to the LEDManagementTask.
 */
OS_EVENT  *SSSLEDCommandQ;
#define SSS_LED_COMMAND_Q_SIZE  30  /* Message capacity of SSSLEDCommandQ */
void *SSSLEDCommandQTbl[SSS_LED_COMMAND_Q_SIZE]; /*Storage for SSSLEDCommandQ*/


/*
 * Handle to our MicroC/OS-II LED Event Flag.  Each flag corresponds to one of
 * the LEDs on the Nios Development board, D0 - D7. 
 */
OS_FLAG_GRP *SSSLEDEventFlag;

/*
 * Handle to our MicroC/OS-II LED Lightshow Semaphore. The semaphore is checked 
 * by the LED7SegLightshowTask each time it updates 7 segment LED displays, 
 * U8 and U9.  The LEDManagementTask grabs the semaphore away from the lightshow task to
 * toggle the lightshow off, and gives up the semaphore to turn the lightshow
 * back on.  The LEDManagementTask does this in response to the CMD_LEDS_LIGHTSHOW
 * command sent from the SSSSimpleSocketServerTask when the user sends a toggle 
 * lightshow command over the TCPIP socket.
 */
OS_EVENT *SSSLEDLightshowSem;

/* Definition of Task Stacks for tasks not invoked by TK_NEWTASK 
 * (do not use NicheStack) 
 */

OS_STK    LEDManagementTaskStk[TASK_STACKSIZE];
OS_STK    LED7SegLightshowTaskStk[TASK_STACKSIZE];

/*
 * Create our MicroC/OS-II resources. All of the resources beginning with 
 * "SSS" are declared in this file, and created in this function.
 */
void SSSCreateOSDataStructs(void)
{
  INT8U error_code;
  
  /*
  * Create the resource for our MicroC/OS-II Queue for sending commands 
  * received on the TCP/IP socket from the SSSSimpleSocketServerTask()
  * to the LEDManagementTask().
  */
  SSSLEDCommandQ = OSQCreate(&SSSLEDCommandQTbl[0], SSS_LED_COMMAND_Q_SIZE);
  if (!SSSLEDCommandQ)
  {
     alt_uCOSIIErrorHandler(EXPANDED_DIAGNOSIS_CODE, 
     "Failed to create SSSLEDCommandQ.\n");
  }
  
 /* Create our MicroC/OS-II LED Lightshow Semaphore.  The semaphore is checked 
  * by the SSSLEDLightshowTask each time it updates 7 segment LED displays, 
  * U8 and U9.  The LEDTask grabs the semaphore away from the lightshow task to
  * toggle the lightshow off, and gives up the semaphore to turn the lightshow
  * back on.  The LEDTask does this in response to the CMD_LEDS_LIGHTSHOW
  * command sent from the SSSSimpleSocketServerTask when the user sends the 
  * toggle lightshow command over the TCPIP socket.
  */
  SSSLEDLightshowSem = OSSemCreate(1);
  if (!SSSLEDLightshowSem)
  {
     alt_uCOSIIErrorHandler(EXPANDED_DIAGNOSIS_CODE, 
                            "Failed to create SSSLEDLightshowSem.\n");
  }
  
 /*
  * Create our MicroC/OS-II LED Event Flag.  Each flag corresponds to one of
  * the LEDs on the Nios Development board, D0 - D7. 
  */   
  SSSLEDEventFlag = OSFlagCreate(0, &error_code);
  if (!SSSLEDEventFlag)
  {
     alt_uCOSIIErrorHandler(error_code, 0);
  }
}

/* This function creates tasks used in this example which do not use sockets.
 * Tasks which use Interniche sockets must be created with TK_NEWTASK.
 */
 
void SSSCreateTasks(void)
{
   INT8U error_code;
  
   error_code = OSTaskCreateExt(LED7SegLightshowTask,
                             NULL,
                             (void *)&LED7SegLightshowTaskStk[TASK_STACKSIZE-1],
                             LED_7SEG_LIGHTSHOW_TASK_PRIORITY,
                             LED_7SEG_LIGHTSHOW_TASK_PRIORITY,
                             LED7SegLightshowTaskStk,
                             TASK_STACKSIZE,
                             NULL,
                             0);
   
   alt_uCOSIIErrorHandler(error_code, 0);
  
   error_code = OSTaskCreateExt(LEDManagementTask,
                              NULL,
                              (void *)&LEDManagementTaskStk[TASK_STACKSIZE-1],
                              LED_MANAGEMENT_TASK_PRIORITY,
                              LED_MANAGEMENT_TASK_PRIORITY,
                              LEDManagementTaskStk,
                              TASK_STACKSIZE,
                              NULL,
                              0);

   alt_uCOSIIErrorHandler(error_code, 0);

}


/*
 * sss_reset_connection()
 * 
 * This routine will, when called, reset our SSSConn struct's members 
 * to a reliable initial state. Note that we set our socket (FD) number to
 * -1 to easily determine whether the connection is in a "reset, ready to go" 
 * state.
 */
void sss_reset_connection(SSSConn* conn)
{
  memset(conn, 0, sizeof(SSSConn));

  conn->fd = -1;
  conn->state = READY;
  conn->rx_wr_pos = conn->rx_buffer;
  conn->rx_rd_pos = conn->rx_buffer;
  return;
}

/*
 * sss_send_menu()
 * 
 * This routine will transmit the menu out to the telnet client.
 */
void sss_send_menu(SSSConn* conn)
{
  alt_u8  tx_buf[SSS_TX_BUF_SIZE];
  alt_u8 *tx_wr_pos = tx_buf;

  tx_wr_pos += sprintf(tx_wr_pos,"=================================\n\r");
  tx_wr_pos += sprintf(tx_wr_pos,"Nios II Simple Socket Server Menu\n\r");
  tx_wr_pos += sprintf(tx_wr_pos,"=================================\n\r");
  tx_wr_pos += sprintf(tx_wr_pos,"0-7: Toggle board LEDs D0 - D7\n\r");
  tx_wr_pos += sprintf(tx_wr_pos,"S: 7-Segment LED Light Show\n\r");
  tx_wr_pos += sprintf(tx_wr_pos,"Q: Terminate session\n\r");
  tx_wr_pos += sprintf(tx_wr_pos,"=================================\n\r");
  tx_wr_pos += sprintf(tx_wr_pos,"Enter your choice & press return:\n\r");

  send(conn->fd, tx_buf, tx_wr_pos - tx_buf, 0);
  
  return;
}

/*
 * sss_handle_accept()
 * 
 * This routine is called when ever our listening socket has an incoming
 * connection request. Since this example has only data transfer socket, 
 * we just look at it to see whether its in use... if so, we accept the 
 * connection request and call the telent_send_menu() routine to transmit
 * instructions to the user. Otherwise, the connection is already in use; 
 * reject the incoming request by immediately closing the new socket.
 * 
 * We'll also print out the client's IP address.
 */
void sss_handle_accept(int listen_socket, SSSConn* conn)
{
  int                 socket, len;
  struct sockaddr_in  incoming_addr;

  len = sizeof(incoming_addr);

  if ((conn)->fd == -1)
  {
     if((socket=accept(listen_socket,(struct sockaddr*)&incoming_addr,&len))<0)
     {
         alt_NetworkErrorHandler(EXPANDED_DIAGNOSIS_CODE,
                                 "[sss_handle_accept] accept failed");
     }
     else
     {
        (conn)->fd = socket;
        //sss_send_menu(conn);
        printf("[sss_handle_accept] accepted connection request from %s\n",
               inet_ntoa(incoming_addr.sin_addr));
     }
  }
  else
  {
    printf("[sss_handle_accept] rejected connection request from %s\n",
           inet_ntoa(incoming_addr.sin_addr));
  }

  return;
}

/*
 * sss_exec_command()
 * 
 * This routine is called whenever we have new, valid receive data from our 
 * sss connection. It will parse through the data simply looking for valid
 * commands to the sss server.
 * 
 * Incoming commands to talk to the board LEDs are handled by sending the 
 * MicroC/OS-II SSSLedCommandQ a pointer to the value we received.
 * 
 * If the user wishes to quit, we set the "close" member of our SSSConn
 * struct, which will be looked at back in sss_handle_receive() when it 
 * comes time to see whether to close the connection or not.
 */
void sss_exec_command(SSSConn* conn)
{
   int bytes_to_process = conn->rx_wr_pos - conn->rx_rd_pos;
   int i, j, height, width;

   INT8U tx_buf[SSS_TX_BUF_SIZE];
   INT8U *tx_wr_pos = tx_buf;

    INT8U error_code;
   
 
   /*
    * "SSSCommand" is declared static so that the data will reside 
    * in the BSS segment. This is done because a pointer to the data in 
    * SSSCommand
    * will be passed via SSSLedCommandQ to the LEDManagementTask.  
    * Therefore SSSCommand cannot be placed on the stack of the 
    * SSSSimpleSocketServerTask, since the LEDManagementTask does not 
    * have access to the stack of the SSSSimpleSocketServerTask.
    */
   static INT32U SSSCommand;
   
   SSSCommand = CMD_LEDS_BIT_0_TOGGLE;

   while(bytes_to_process--)
   {
      SSSCommand = toupper(*(conn->rx_rd_pos++));
    
      if(SSSCommand >= ' ' && SSSCommand <= '~')
      {
         if (SSSCommand == CMD_QUIT)
         {
            tx_wr_pos += sprintf(tx_wr_pos,"Terminating connection.\n\n\r");
            conn->close = 1;
         }
         else
         {
            error_code = OSQPost(SSSLEDCommandQ, (void *)SSSCommand);    

            alt_SSSErrorHandler(error_code, 0);
         }
      }
   }             

  send(conn->fd, tx_buf, tx_wr_pos - tx_buf, 0);  
  
  return;
}
//função pra mostrar as coisas no lcd
static void lcd_mostrar_veiculo(const char *placa, int vel, const char *status)
{
	//linha 1 com 16 caracteres de tamanho e linha 2 com 16 caracteres de tamanho último \0
	char l1[17], l2[17];

	snprintf(l1, sizeof(l1), "%-7.7s %3d km/h", placa ? placa : "", vel);
	snprintf(l2, sizeof(l2), "%-16.16s0", status);

	LCD_Clear();
	LCD_Line1();
	LCD_Show_Text(l1);
	LCD_Line2();
	LCD_Show_Text(l2);

}

static void leds_mostrar_veiculo(int infr_vel, int infr_rod)
{
	alt_u32 verde = 0;
	alt_u32 vermelho =0;

	if(infr_vel == 0 && infr_rod == 0)
	{
		verde = 0xFF;           /* tudo ok: 9 verdes */
	}
	else
	{
		if(infr_rod == 1) vermelho |= 0x0000F; //acende só 2 pq é moderada
		if(infr_vel == 1 ) vermelho |= 0x0000F; //acende só 2 leds pq é moderada
		if(infr_vel == 2) vermelho |= 0x3FFFF; //acende 8 leds pq é grave
	    //if(infr_vel != 0 && infr_rod == 1) vermelho |= 0x3FFFF; //acende todos
	}

    IOWR_ALTERA_AVALON_PIO_DATA(LED_GREEN_BASE, verde);
    IOWR_ALTERA_AVALON_PIO_DATA(LED_RED_BASE, vermelho);
}

//funções para processar as mensagens que recebe do navegador

static alt_u32 empacotar_chars(const char *s, int len)
{
    alt_u32 val = 0;
    int i;
    unsigned char c;

    for (i = 0; i < len; i++)
    {
        c = (s && s[i] != '\0') ? (unsigned char)s[i] : 0;
        val = (val << 8) | c;
    }
    return val;
}

static void processar_mensagem_hw(char *body, char *status_out1, size_t status_sz1, char *status_out2, size_t status_sz2, char *motivo_out1, size_t motivo_sz1,char *motivo_out2, size_t motivo_sz2,
		char *horario_pico_out, size_t horario_pico_sz, int *qtd_infra_vel_out, int *qtd_infra_rod_out, int *qtd_infra_total_out)
{
	//pega só o tipo da mensagem
    char *tipo = strtok(body, ";");
    snprintf(motivo_out1, motivo_sz1, "-");
    snprintf(motivo_out2, motivo_sz2, "-");
    snprintf(status_out1, status_sz1, "-");
    snprintf(status_out2, status_sz2, "SEM MULTA");
    snprintf(horario_pico_out, horario_pico_sz, "-");

    if (tipo == NULL)
    {
        snprintf(status_out1, status_sz1, "FORMATO_INVALIDO");
        return;
    }

    // se for configuração
    if (strcmp(tipo, "CFG") == 0)
    {
    	//separa pelas vírgulas a velocidade e CFG;70;8
        char *vel_str = strtok(NULL, ";");
        char *rod_str = strtok(NULL, ";\r\n");

        int vel_cfg = vel_str ? atoi(vel_str) : 0;
        int rod_dig = rod_str ? atoi(rod_str) : 0;

        alt_u32 cfg = ((alt_u32)(vel_cfg & 0x3FF)) |          /* [9:0]  velocidade (até 1023) */
                      (((alt_u32)(rod_dig & 0xF)) << 10);     /* [13:10] rodízio */

        //envia pra placa
        IOWR(USER_HW_BASE, 1, cfg);

        printf("[HW CFG] vel_via=%d | rodizio=%d\n", vel_cfg, rod_dig);
        snprintf(status_out1, status_sz1, "CFG_OK");
    }
    // se for veiculo
    else if (strcmp(tipo, "VEI") == 0)
    {
    	//separa a placa, a velocidade e a data/hora por vírgulas VEI;XYZ9K88;68;12/11/2026 08:12:33
        char *placa     = strtok(NULL, ";");
        char *vel_str   = strtok(NULL, ";");
        char *data_hora = strtok(NULL, ";\r\n");
        int seg_dia = 0;

        const char *hora_str = NULL;
        if (data_hora)
        {
            char *espaco = strchr(data_hora, ' ');
            if (espaco) {
                hora_str = espaco + 1; /* aponta direto para "07:45:10" */
            }
            int hora = 0, minutos = 0, segundos = 0;
            if (sscanf(hora_str, "%d:%d:%d", &hora, &minutos, &segundos) == 3)
            {
            	if (hora >= 0 && hora < 24 && minutos >= 0 && minutos < 60 && segundos >= 0 && segundos < 60) seg_dia = (hora * 3600) + (minutos * 60) + segundos;
            }
        }

        int vel_veiculo = vel_str ? atoi(vel_str) : 0;

        char sup4[4] = {0};
        char inf3[3] = {0};
        if (placa)
        {
            int p_len = (int)strlen(placa);
            int i;
            for (i = 0; i < 4 && i < p_len; i++)
            {
                sup4[i] = placa[i];
            }
            if (p_len > 3)
            {
                int start = p_len - 3;
                if (start < 0) start = 0;
                for (i = 0; i < 3 && (start + i) < p_len; i++)
                {
                    inf3[i] = placa[start + i];
                }
            }
        }

        //envia pra placa
        //a velocidade do carro
        IOWR(USER_HW_BASE, 0, (alt_u32)vel_veiculo);
        //caracteres superiores da placa
        IOWR(USER_HW_BASE, 2, empacotar_chars(sup4, 4));
        //caracteres inferiores da placa
        IOWR(USER_HW_BASE, 3, empacotar_chars(inf3, 3));

        //alt_u32 ts_val = data_hora ? (alt_u32)strtoul(data_hora, NULL, 10) : 0;
        //data e hora
        IOWR(USER_HW_BASE, 4, seg_dia);

        if (qtd_infra_vel_out) *qtd_infra_vel_out = 0;
        if (qtd_infra_rod_out) *qtd_infra_rod_out = 0;
        if (qtd_infra_total_out) *qtd_infra_total_out = 0;

        //leio o status de infração
        alt_u32 status  = IORD(USER_HW_BASE, 0);    /* REG_STATUS_RD */
        int infr_vel   = status & 0x3;          /* 0=ok, 1=moderada, 2=grave */
        int infr_rod   = (status >> 2) & 0x1;
        int horario_pico = (status >> 3)& 0x1;

        const char *pico;
        if(horario_pico) pico = "SIM";
        else pico = "NAO";

        //leio a quantidade de infrações por velocidade
        if (qtd_infra_vel_out) *qtd_infra_vel_out = (int)IORD(USER_HW_BASE, 1);
        printf("qtd infra vel %d\n", *qtd_infra_vel_out);
        //leio a quantidade de infrações por rodizio
        if (qtd_infra_rod_out) *qtd_infra_rod_out = (int)IORD(USER_HW_BASE, 2);
        printf("qtd infra rod %d\n", *qtd_infra_rod_out);
        if (qtd_infra_total_out) *qtd_infra_total_out = (int)IORD(USER_HW_BASE, 3);
        printf("qtd infra total %d\n", *qtd_infra_total_out);

        printf("[HW VEI] placa=%s | vel=%d | dt=%s\n", placa ? placa : "", vel_veiculo, data_hora ? data_hora : "");

        printf("[HW] status=0x%08lX vel=%d rodizio=%d\n", (unsigned long)status, infr_vel, infr_rod);

		const char *resumo_multa1 = "SEM MULTA";
		const char *resumo_multa2 = "SEM MULTA";
		if (infr_vel == 1) resumo_multa1 = "MULTA MODERADA";
		else if (infr_vel == 2) resumo_multa1 = "MULTA GRAVE";
		if (infr_rod == 1) resumo_multa2 = "MULTA MODERADA";

		lcd_mostrar_veiculo(placa, vel_veiculo, resumo_multa1);
		leds_mostrar_veiculo(infr_vel, 0);
		if (infr_rod == '1' && infr_vel == '0') lcd_mostrar_veiculo(placa, vel_veiculo, resumo_multa2);
		if (infr_rod == '1' && infr_vel == '0') leds_mostrar_veiculo(0, infr_rod);

		const char *motivo1 = "-";          /* sem infração */
		const char *motivo2 = "-";

		if (infr_vel != 0) motivo1 = "VELOCIDADE";
		if (infr_rod != 0) motivo2 = "RODIZIO";

		snprintf(status_out1, status_sz1, "%s", resumo_multa1);
		snprintf(status_out2, status_sz2, "%s", resumo_multa2);
		snprintf(motivo_out1, motivo_sz1, "%s", motivo1);
		snprintf(motivo_out2, motivo_sz2, "%s", motivo2);
		snprintf(horario_pico_out, horario_pico_sz, "%s", pico);
    }
    else
    {
    	snprintf(status_out1, status_sz1, "COMANDO_DESCONHECIDO");
    }
}
/*
 * sss_handle_receive()
 * 
 * This routine is called whenever there is a sss connection established and
 * the socket assocaited with that connection has incoming data. We will first
 * look for a newline "\n" character to see if the user has entered something 
 * and pressed 'return'. If there is no newline in the buffer, we'll attempt
 * to receive data from the listening socket until there is.
 * 
 * The connection will remain open until the user enters "Q\n" or "q\n", as
 * deterimined by repeatedly calling recv(), and once a newline is found, 
 * calling sss_exec_command(), which will determine whether the quit 
 * command was received.
 * 
 * Finally, each time we receive data we must manage our receive-side buffer.
 * New data is received from the sss socket onto the head of the buffer,
 * and popped off from the beginning of the buffer with the 
 * sss_exec_command() routine. Aside from these, we must move incoming
 * (un-processed) data to buffer start as appropriate and keep track of 
 * associated pointers.
 */
void sss_handle_receive(SSSConn* conn)
{
  int data_used = 0, rx_code = 0;
  INT8U *lf_addr; 
  
  size_t prev_buflen = 0;
  size_t buflen = 0;

  // Variáveis do picohttpparser
  const char *method, *path;
  int minor_version;
  struct phr_header headers[32];
  size_t method_len, path_len, num_headers;
  int pret;

  conn->rx_rd_pos = conn->rx_buffer;
  conn->rx_wr_pos = conn->rx_buffer;
  memset(conn->rx_buffer, 0, SSS_RX_BUF_SIZE);

  printf("\n--- [Nova conexao recebida] ---\n");

  while (conn->state != CLOSE)
  {
	  rx_code = recv(conn->fd, conn->rx_wr_pos,
					 SSS_RX_BUF_SIZE - buflen - 1, 0);

	  if (rx_code <= 0)
	  {
		  printf("[INFO] Conexao encerrada pelo cliente ou erro (rx_code=%d)\n", rx_code);
		  conn->state = CLOSE;
		  break;
	  }

	  prev_buflen = buflen;
	  buflen += rx_code;
	  conn->rx_wr_pos += rx_code;
	  *conn->rx_wr_pos = '\0';

	  // Faz o parse do cabeçalho HTTP
	  num_headers = sizeof(headers) / sizeof(headers[0]);
	  pret = phr_parse_request((const char *)conn->rx_buffer, buflen,
							   &method, &method_len,
							   &path, &path_len,
							   &minor_version,
							   headers, &num_headers,
							   prev_buflen);

	  if (pret > 0)
	  {
		  //caso ele manda um options
		  if (method_len == 7 && strncmp(method, "OPTIONS", 7) == 0)
		  {
		      const char *preflight =
		          "HTTP/1.1 204 No Content\r\n"
		          "Access-Control-Allow-Origin: *\r\n"
		          "Access-Control-Allow-Methods: POST, GET, OPTIONS\r\n"
		          "Access-Control-Allow-Headers: Content-Type\r\n"
		          "Content-Length: 0\r\n"
		          "Connection: close\r\n\r\n";
		      send(conn->fd, preflight, strlen(preflight), 0);
		      conn->state = CLOSE;
		      break;
		  }

		  int content_length = 0;
		  size_t i;

		  for (i = 0; i < num_headers; i++)
		  {
			  if (headers[i].name_len == 14 &&
				  strncasecmp(headers[i].name, "Content-Length", 14) == 0)
			  {
				  content_length = atoi(headers[i].value);
				  break;
			  }
		  }

		  int body_recebido = buflen - pret;
		  //recebi tudo
		  if (body_recebido >= content_length)
		  {
			  char *body = (char *)conn->rx_buffer + pret;
			  body[content_length] = '\0';

			  // PRINTA NA TELA (Console do Nios II) O QUE CHEGOU
			  printf("Metodo HTTP: %.*s\n", (int)method_len, method);
			  printf("Content-Length: %d bytes\n", content_length);
			  printf("BODY RECEBIDO: [%s]\n", body);
			  printf("-------------------------------\n");

			  //variável pra retornar se esse veículo foi infrator ou não
			  char status_hw1[32];
			  char status_hw2[32];
			  char motivo_hw1[24] = "-";
			  char motivo_hw2[24] = "-";
			  char horario_pico[5];
			  int total_infra_vel = 0, total_infra_rod = 0, total_infra_lote = 0;
			  processar_mensagem_hw(body, status_hw1, sizeof(status_hw1), status_hw2, sizeof(status_hw2), motivo_hw1, sizeof(motivo_hw1), motivo_hw2, sizeof(motivo_hw2),
			                        horario_pico, sizeof(horario_pico), &total_infra_vel, &total_infra_rod, &total_infra_lote);

			  char corpo[512];
			  snprintf(corpo, sizeof(corpo),
			      "{\"status1\":\"%s\",\"motivo1\":\"%s\",\"status2\":\"%s\",\"motivo2\":\"%s\",\"qtd_infra_vel\":%d,\"qtd_infra_rod\":%d,\"qtd_infra_lote\":%d,\"pico\":\"%s\"}",
			      status_hw1, motivo_hw1, status_hw2, motivo_hw2, total_infra_vel, total_infra_rod, total_infra_lote, horario_pico);

			  char resposta[768];
			  int n = snprintf(resposta, sizeof(resposta),
			                   "HTTP/1.1 200 OK\r\n"
			                   "Access-Control-Allow-Origin: *\r\n"
			                   "Content-Type: application/json\r\n"
			                   "Content-Length: %d\r\n"
			                   "Connection: close\r\n\r\n%s",
			                   (int)strlen(corpo), corpo);

			  send(conn->fd, resposta, n, 0);
			  conn->state = CLOSE;
			  break;
		  }
	  }
	  else if (pret == -1)
	  {
		  printf("[ERRO] Requisicao HTTP invalida! Buffer bruto:\n%s\n", conn->rx_buffer);
		  conn->state = CLOSE;
		  break;
	  }
  }

  printf("[sss_handle_receive] closing connection\n");
  close(conn->fd);
  sss_reset_connection(conn);
  
  //return;
}

/*
 * SSSSimpleSocketServerTask()
 * 
 * This MicroC/OS-II thread spins forever after first establishing a listening
 * socket for our sss connection, binding it, and listening. Once setup,
 * it perpetually waits for incoming data to either the listening socket, or
 * (if a connection is active), the sss data socket. When data arrives, 
 * the approrpriate routine is called to either accept/reject a connection 
 * request, or process incoming data.
 */
void SSSSimpleSocketServerTask()
{
	short USAR_SERVER = 1;


	int fd_listen, max_socket;
	struct sockaddr_in addr;
	static SSSConn conn;
	fd_set readfds;

	struct sockaddr_in sa;
	int res;
	int SocketFD;

	if (USAR_SERVER == 0)
	{
		SocketFD = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (SocketFD == -1) {
			perror("cannot create socket");
			exit(EXIT_FAILURE);
		}

		memset(&sa, 0, sizeof sa);

		sa.sin_family = AF_INET;
		sa.sin_port = htons(30);
		res = inet_pton(AF_INET, "10.3.2.82", &sa.sin_addr);

		if (connect(SocketFD, (struct sockaddr *)&sa, sizeof sa) == -1) {
			perror("connect failed");
			close(SocketFD);
			exit(EXIT_FAILURE);
		}

		/* perform read write operations ... */
		while(1);

		shutdown(SocketFD, SHUT_RDWR);

		close(SocketFD);
		return;
	}
	/*
	* Sockets primer...
	* The socket() call creates an endpoint for TCP of UDP communication. It
	* returns a descriptor (similar to a file descriptor) that we call fd_listen,
	* or, "the socket we're listening on for connection requests" in our sss
	* server example.
	*
	* Traditionally, in the Sockets API, PF_INET and AF_INET is used for the
	* protocol and address families respectively. However, there is usually only
	* 1 address per protocol family. Thus PF_INET and AF_INET can be interchanged.
	* In the case of NicheStack, only the use of AF_INET is supported.
	* PF_INET is not supported in NicheStack.
	*/
	if ((fd_listen = socket(AF_INET, SOCK_STREAM, 0)) < 0)
	{
		alt_NetworkErrorHandler(EXPANDED_DIAGNOSIS_CODE,"[sss_task] Socket creation failed");
	}

	/*
	* Sockets primer, continued...
	* Calling bind() associates a socket created with socket() to a particular IP
	* port and incoming address. In this case we're binding to SSS_PORT and to
	* INADDR_ANY address (allowing anyone to connect to us. Bind may fail for
	* various reasons, but the most common is that some other socket is bound to
	* the port we're requesting.
	*/
	addr.sin_family = AF_INET;
	addr.sin_port = htons(SSS_PORT);
	addr.sin_addr.s_addr = INADDR_ANY;

	if ((bind(fd_listen,(struct sockaddr *)&addr,sizeof(addr))) < 0)
	{
		alt_NetworkErrorHandler(EXPANDED_DIAGNOSIS_CODE,"[sss_task] Bind failed");
	}

	/*
	* Sockets primer, continued...
	* The listen socket is a socket which is waiting for incoming connections.
	* This call to listen will block (i.e. not return) until someone tries to
	* connect to this port.
	*/
	if ((listen(fd_listen,1)) < 0)
	{
		alt_NetworkErrorHandler(EXPANDED_DIAGNOSIS_CODE,"[sss_task] Listen failed");
	}

	/* At this point we have successfully created a socket which is listening
	* on SSS_PORT for connection requests from any remote address.
	*/
	sss_reset_connection(&conn);
	printf("[sss_task] Simple Socket Server listening on port %d\n", SSS_PORT);

	while(1)
	{
		/*
		 * For those not familiar with sockets programming...
		 * The select() call below basically tells the TCPIP stack to return
		 * from this call when any of the events I have expressed an interest
		 * in happen (it blocks until our call to select() is satisfied).
		 *
		 * In the call below we're only interested in either someone trying to
		 * connect to us, or data being available to read on a socket, both of
		 * these are a read event as far as select is called.
		 *
		 * The sockets we're interested in are passed in in the readfds
		 * parameter, the format of the readfds is implementation dependant
		 * Hence there are standard MACROs for setting/reading the values:
		 *
		 *   FD_ZERO  - Zero's out the sockets we're interested in
		 *   FD_SET   - Adds a socket to those we're interested in
		 *   FD_ISSET - Tests whether the chosen socket is set
		 */
		FD_ZERO(&readfds);
		FD_SET(fd_listen, &readfds);
		max_socket = fd_listen+1;



		if (conn.fd != -1)
		{
			FD_SET(conn.fd, &readfds);
			if (max_socket <= conn.fd)
			{
				max_socket = conn.fd+1;
			}
		}

		select(max_socket, &readfds, NULL, NULL, NULL);

		/*
		 * If fd_listen (the listening socket we originally created in this thread
		 * is "set" in readfs, then we have an incoming connection request. We'll
		 * call a routine to explicitly accept or deny the incoming connection
		 * request (in this example, we accept a single connection and reject any
		 * others that come in while the connection is open).
		 */
		if (FD_ISSET(fd_listen, &readfds))
		{
		  sss_handle_accept(fd_listen, &conn);
		}
		/*
		 * If sss_handle_accept() accepts the connection, it creates *another*
		 * socket for sending/receiving data over sss. Note that this socket is
		 * independant of the listening socket we created above. This socket's
		 * descriptor is stored in conn.fd. If conn.fs is set in readfs... we have
		 * incoming data for our sss server, and we call our receiver routine
		 * to process it.
		 */
		else
		{
			if ((conn.fd != -1) && FD_ISSET(conn.fd, &readfds))
			{
				sss_handle_receive(&conn);
			}
		}
	} /* while(1) */
}



/******************************************************************************
*                                                                             *
* License Agreement                                                           *
*                                                                             *
* Copyright (c) 2009 Altera Corporation, San Jose, California, USA.           *
* All rights reserved.                                                        *
*                                                                             *
* Permission is hereby granted, free of charge, to any person obtaining a     *
* copy of this software and associated documentation files (the "Software"),  *
* to deal in the Software without restriction, including without limitation   *
* the rights to use, copy, modify, merge, publish, distribute, sublicense,    *
* and/or sell copies of the Software, and to permit persons to whom the       *
* Software is furnished to do so, subject to the following conditions:        *
*                                                                             *
* The above copyright notice and this permission notice shall be included in  *
* all copies or substantial portions of the Software.                         *
*                                                                             *
* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR  *
* IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,    *
* FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE *
* AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER      *
* LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING     *
* FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER         *
* DEALINGS IN THE SOFTWARE.                                                   *
*                                                                             *
* This agreement shall be governed in all respects by the laws of the State   *
* of California and by the laws of the United States of America.              *
* Altera does not recommend, suggest or require that this reference design    *
* file be used in conjunction or combination with any other product.          *
******************************************************************************/
