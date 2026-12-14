# Sistema de Radar e Painel de Mensagens Variáveis (PMV)

**Autores:** Guilherme de Souza Carneiro Garcia e Laura Knoll Garcia de Oliveira  
**Instituição:** Universidade Tecnológica Federal do Paraná (UTFPR) — Departamento Acadêmico de Eletrônica  
**Disciplina:** Lógica Reconfigurável — **Docente:** Prof. Luiz Fernando Copetti  
**Data:** Dezembro de 2026

---

## Sumário

- [1. Introdução](#1-introdução)
- [2. Fluxo de Funcionamento — Cliente Web](#2-fluxo-de-funcionamento--cliente-web)
- [3. Placa DE2 e Software Embarcado (Nios II)](#3-placa-de2-e-software-embarcado-nios-ii)
  - [3.1 Recepção e Parsing HTTP](#31-recepção-e-parsing-http)
  - [3.2 Interação com o Hardware do Radar (`USER_HW`) e Periféricos](#32-interação-com-o-hardware-do-radar-user_hw-e-periféricos)
  - [3.3 Diagrama de Blocos do Sistema](#33-diagrama-de-blocos-do-sistema)
  - [3.4 Demonstração do Sistema](#34-demonstração-do-sistema)
- [4. Hardware do Radar (`USER_HW` em VHDL)](#4-hardware-do-radar-user_hw-em-vhdl)
  - [4.1 Banco de Registradores e Lógica Sequencial](#41-banco-de-registradores-e-lógica-sequencial)
  - [4.2 Caminho de Dados Combinacional (Classificação)](#42-caminho-de-dados-combinacional-classificação)
  - [4.3 Multiplexador de Saída](#43-multiplexador-de-saída)
- [5. Vídeo de Funcionamento](#5-vídeo-de-funcionamento)
- [6. Conclusão e Ideias para Trabalhos Futuros](#6-conclusão-e-ideias-para-trabalhos-futuros)

---

## 1. Introdução

O sistema de radar e o painel de mensagens variáveis (PMV) é um sistema integrado que procura simular um painel de trânsito integrado a um radar. Conforme são enviadas as informações para o painel, o sistema de radar autua o motorista de acordo com a velocidade e a placa, e também registra o total de multas por velocidade e número de rodízio. Após isso, o sistema exibe em um display LCD as informações da placa, da velocidade e do status da infração do infrator, além de interagir com os LEDs da placa Cyclone DE2.

O objetivo com o projeto é simular um sistema que integra vários serviços diferentes: cliente/servidor Web, protocolo TCP/IP e servidor DHCP, protocolo HTTP, linguagem VHDL em uma FPGA junto a um sistema embarcado que roda o Nios II como processador, que possibilita ler código em C para a comunicação cliente/servidor e escrita/leituras nos periféricos. Esse sistema também tem o objetivo de educar os motoristas no trânsito para criar um ambiente melhor para todos.

![Exemplo de um Painel de Mensagens Variáveis (PMV)](Relatorio_Final/images/PMV.jpg)  
*Exemplo de um Painel de Mensagens Variáveis (PMV). Fonte: [Thomas Vlerick, Flickr (2011)](https://www.flickr.com/photos/jumpv/5905752855/).*

---

## 2. Fluxo de Funcionamento — Cliente Web

A seguir, é descrito todo o fluxo de funcionamento do sistema e como as tecnologias introduzidas acima são integradas.

O fluxo de funcionamento começa na tela do computador, onde é executado um cliente Web (`pagina.html` + `script.js`) que atua como Centro de Controle de Tráfego. Dentro dele, o usuário pode configurar o IP do servidor que vai rodar o PMV, a velocidade máxima para a via na qual o radar estaria configurado e o dígito de rodízio que indica quais veículos não poderiam estar circulando naquele dia. O cliente também atua como "sensor de velocidade" do radar que, através de um arquivo `.csv`, contém uma lista de informações coletadas sobre o carro que passou naquele instante, como placa, velocidade, data e hora, e manda ao servidor.

![Página Web do Centro de Controle de Tráfego](Relatorio_Final/images/pag_servidor.png)  
*Página Web do Centro de Controle de Tráfego.*

Na página acima é possível visualizar os campos onde o usuário que controla o sistema pode digitar essas informações. Ao clicar em **"Enviar"**, o usuário poderá conferir o resultado da auditoria no preenchimento da tabela abaixo do botão enviar, que possui os campos `Placa`, `Velocidade`, `Data/Hora`, `Status`, `Motivo` e `Horário de Pico` e é preenchida progressivamente a cada vez que o PMV envia as informações de volta. O cliente envia uma linha do arquivo `.csv` e espera o retorno com as informações para preencher a tabela, mas o processo é suficientemente rápido para que o usuário tenha uma sensação de interatividade. Também é possível baixar o resultado das autuações clicando no botão **"Baixar CSV"**, que transforma a tabela exibida na página em um arquivo `.csv`.

Ao clicar no botão **"Enviar"**, a página opera sob o JavaScript e toma as seguintes ações:

1. Lê o IP digitado pelo usuário e confere se foi escolhido um arquivo `.csv`, senão devolve um *pop-up* exigindo que o usuário selecione um arquivo.
2. Usa a API `FileReader` para iniciar a leitura do arquivo `.csv` como texto, usando a diretiva `async` não bloqueante, assim o usuário pode interagir na página enquanto ocorre a leitura.
3. Limpa a tabela e o resultado anterior que pudesse estar gravado para o caso de haver informações do último lote.
4. Lê o conteúdo do CSV e faz o *split* para quebrar o texto nas linhas presentes no arquivo, guardando-as em memória.
5. Envia as configurações de radar para o servidor Web rodando na DE2 que controla o PMV e o hardware do radar, operando da seguinte maneira:
   1. Lê a velocidade limite da via e o dígito de rodízio digitados.
   2. Monta uma string no protocolo lido pela placa, no formato `CFG;<velocidade>;<rodizio>`, para informar à placa que se trata de um pacote de configuração.
   3. Envia a requisição HTTP do tipo `text/plain` e espera um retorno da placa.
6. Recebido o retorno da configuração, o programa entra em um loop que, para cada veículo:
   1. Remove espaços extras entre as linhas (`trim`).
   2. Envia o veículo para o servidor Web na DE2 em `text/plain`, no formato `VEI;<placa>;<velocidade_veiculo>;<data_e_hora>` (`DD/MM/AAAA HH:MM:SS`).
   3. Espera a resposta em JSON do servidor com a análise da linha.
   4. Recebida a análise, insere as informações enviadas, o status, o motivo e se foi identificado horário de pico numa nova linha da tabela, atualizando os resultados.
   5. Aguarda dois segundos até mandar o próximo carro, assim o PMV consegue atualizar a mensagem no display LCD e nos LEDs da DE2.

O botão de **"Baixar CSV"** junta as informações na tabela exibida pela página em um arquivo CSV (`relatorio_infracoes.csv`) e entrega para o usuário armazenar no seu computador, para uma futura análise de dados. No início do arquivo há um cabeçalho, onde na primeira linha é gravada a velocidade da via, na segunda linha o dígito de rodízio e na terceira linha a data da geração do arquivo. A quarta linha fica em branco, na quinta linha ficam os nomes das colunas e a partir da sexta linha são preenchidas as autuações no formato `Placa;Velocidade;Data/Hora;Status;Motivo`, onde `Status` indica se o usuário cometeu uma infração (`"SEM MULTA"`, `"MULTA MODERADA"` ou `"MULTA GRAVE"`) e `Motivo` indica qual foi o motivo dessa infração (`"VELOCIDADE"` ou `"RODIZIO"`).

---

## 3. Placa DE2 e Software Embarcado (Nios II)

As informações processadas pelo navegador são enviadas à placa Altera DE2 (Cyclone II) através do protocolo TCP/IP. O software rodando dentro da placa usa como base o projeto final de **Geovana Franco Santos e Jimmy Yuji Tanamati Soares** (*Projeto Final*, UTFPR — Departamentos Acadêmicos de Eletrônica e Informática, Curitiba, 2018), gentilmente compartilhado pelo professor, que por sua vez usa como base o projeto-exemplo `simple_socket_server` da Altera. Ele utiliza o Nios II para a implementação do servidor Web que se comunica com o cliente Web e o hardware do radar (`USER_HW`). Esse projeto implementa a obtenção do IP via DHCP e roda através dos arquivos `network_utilities.c` e `iniche_init.c`, que abstraem esse mecanismo.

Já na placa, as principais funções executadas são as do arquivo `simple_socket_server.c`. Aqui o fluxo de informações é direto, então adaptamos todo o ciclo de recepção e transmissão de forma síncrona em uma única tarefa que realiza o fluxo de recepção e *parsing* da requisição HTTP via socket, envia as informações para o `USER_HW` fazer o processamento do radar e escreve a resposta nos periféricos da tela LCD e nos LEDs, para por fim enviar a resposta para o cliente Web.

### 3.1 Recepção e Parsing HTTP

É criado um socket TCP que escuta a porta `80` (padrão HTTP), esperando uma nova conexão com os pacotes que chegam do cliente Web. Considerando que as inicializações iniciais já aconteceram, quando chega uma nova conexão é chamada a função `sss_handle_accept()`, que define `conn.fd`, e na próxima iteração, como há dados prontos em `conn.fd`, é chamada a função `sss_handle_receive()`.

Feita a conexão, os bytes que vão sendo carregados são diretamente passados à função `phr_parse_request()` da biblioteca `picohttpparser`, que quebra e valida os *headers* das requisições HTTP, e validamos manualmente se toda a requisição (cabeçalho + corpo) chegou monitorando o tamanho do fluxo de dados, que deve corresponder ao `Content-Length` enviado na rede. Como descrito anteriormente, o cliente Web manda dois tipos de mensagem, uma de configuração (`CFG`) e uma de veículo (`VEI`), chamando `processar_mensagem_hw()` e enviando o `body` da mensagem e variáveis para armazenar as informações de status, motivo, horário de pico e os totais de infrações (geral, por velocidade e por rodízio).

No final, depois de o radar processar os dados e sair da função `processar_mensagem_hw()`, a execução retorna para a função `sss_handle_receive()`, onde o resultado é gravado numa variável de resposta em formato JSON — com os status, os motivos e as quantidades de infrações — e formatado no *body* de uma resposta `HTTP/1.1 200 OK` para ser enviado ao navegador, e a conexão é fechada. O navegador identifica o status OK na resposta para tratar os dados, mostrando-os na tabela e na contagem de autuações.

### 3.2 Interação com o Hardware do Radar (`USER_HW`) e Periféricos

A interação com o sistema do radar é feita após o *parsing* do HTTP e a verificação de todos os bytes da requisição terem chegado. Chamamos a função `processar_mensagem_hw()`, que recebe o corpo da requisição e armazena as respostas do `USER_HW` em buffers. A primeira ação feita pela função é ler os 3 primeiros caracteres do `body`, que representam o tipo da mensagem, e ver se é do tipo `CFG` ou `VEI`.

#### Mapa de Registradores do `USER_HW` (Avalon-MM, base `0x01A82000`)

**Registradores de Escrita (`IOWR` / `ESCREVER = '1'`):**

| Offset (`ADD`) | Registrador no VHDL | Bits | Descrição do Campo |
| :---: | :--- | :---: | :--- |
| `0` (`000`) | `REG_VEL_MEDIA_WR` | `[31:10]` | Reservado (`0`) |
| | | `[9:0]` | Velocidade medida do veículo (0 a 1023 km/h) |
| `1` (`001`) | `REG_VEL_VIA_CARACTERE_RODIZIO_WR` | `[31:14]` | Reservado (`0`) |
| | | `[13:10]` | Dígito final restrito no rodízio (0 a 9) |
| | | `[9:0]` | Limite de velocidade da via (0 a 1023 km/h; a escrita também zera os contadores) |
| `2` (`010`) | `REG_4CARACTERES_PLACA_SUP_WR` | `[31:24]` | 1º caractere ASCII da placa (`placa[0]`) |
| | | `[23:16]` | 2º caractere ASCII da placa (`placa[1]`) |
| | | `[15:8]` | 3º caractere ASCII da placa (`placa[2]`) |
| | | `[7:0]` | 4º caractere ASCII da placa (`placa[3]`) |
| `3` (`011`) | `REG_3CARACTERES_PLACA_INF_WR` | `[31:24]` | Não utilizado (`0x00`) |
| | | `[23:16]` | 5º caractere ASCII da placa (`placa[4]`) |
| | | `[15:8]` | 6º caractere ASCII da placa (`placa[5]`) |
| | | `[7:0]` | 7º caractere ASCII da placa (`placa[6]`; bits `[3:0]` contêm o dígito final 0–9) |
| `4` (`100`) | `REG_CARIMBO_TEMPO_WR` | `[31:0]` | Horário em segundos do dia (0 a 86 399 s; a escrita dispara o incremento dos contadores) |

**Registradores de Leitura (`IORD` / `LER = '1'`):**

| Offset (`ADD`) | Registrador no VHDL | Bits | Descrição do Campo |
| :---: | :--- | :---: | :--- |
| `0` (`000`) | `REG_STATUS_RD` | `[31:4]` | Reservado (`0`) |
| | | `[3]` | Horário de pico (`0` = não, `1` = sim) |
| | | `[2]` | Infração de rodízio (`0` = regular, `1` = multa moderada) |
| | | `[1:0]` | Infração de velocidade (`00` = sem multa, `01` = moderada $\le 20\%$, `10` = grave $> 20\%$) |
| `1` (`001`) | `REG_QTD_INFRACAO_VEL_RD` | `[31:0]` | Total acumulado de infrações de velocidade no lote |
| `2` (`010`) | `REG_QTD_INFRACAO_RODIZIO_RD` | `[31:0]` | Total acumulado de infrações de rodízio no lote |
| `3` (`011`) | `REG_QTD_INFRACAO_RD` | `[31:0]` | Total geral de infrações acumuladas no lote (velocidade + rodízio) |

#### Função `processar_mensagem_hw()`

- **`CFG`:** Caso seja uma mensagem de configuração `CFG;<velocidade>;<rodizio>`, é feito um *split* por `;` para separar a velocidade e o dígito, e esses valores são colocados em uma variável de 32 bits, onde nos bits `[9:0]` é escrito o valor da velocidade e nos bits `[13:10]` é escrito o dígito final restrito no rodízio. Com isso é feito um `IOWR` desse valor de 32 bits no registrador `1` (`REG_VEL_VIA_CARACTERE_RODIZIO_WR`) do `USER_HW`; a escrita nesse registrador também zera os contadores de infração para o começo da contagem de um novo lote de veículos. O status enviado para o cliente Web nesse caso é `"CFG_OK"`, que permite que ele comece a enviar os veículos.
- **`VEI`:** Caso seja uma mensagem de veículo `VEI;<placa>;<velocidade_veiculo>;<data_e_hora>` (`DD/MM/AAAA HH:MM:SS`), é feito um *split* por `;` para separar a placa, a velocidade e a data/hora, e são seguidos os seguintes passos:
  1. Do valor data/hora, pegamos apenas o valor do horário e convertemos `HH:MM:SS` em segundos pela fórmula $\text{seg}_{\text{dia}} = \text{hora} \cdot 3600 + \text{min} \cdot 60 + \text{seg}$, armazenando na variável `seg_dia`.
  2. Já a placa, dividimos em duas variáveis separadas — a dos 4 caracteres superiores (`sup4`) e a dos 3 caracteres inferiores (`inf3`) — com o auxílio da função `empacotar_chars()`.
  3. É feita a escrita (`IOWR`) nos registradores do `USER_HW` na seguinte ordem:
     - `vel_veiculo` no registrador `0` (`REG_VEL_MEDIA_WR`);
     - `sup4` no registrador `2` (`REG_4CARACTERES_PLACA_SUP_WR`);
     - `inf3` no registrador `3` (`REG_3CARACTERES_PLACA_INF_WR`);
     - `seg_dia` no registrador `4` (`REG_CARIMBO_TEMPO_WR`), escrita que dispara o incremento dos contadores internos do hardware.
  4. Em seguida são feitas as leituras (`IORD`):
     - **`REG_STATUS_RD` (registrador `0`):** os bits `[1:0]` indicam a infração de velocidade (`0` = `"SEM MULTA"`, `1` = `"MULTA MODERADA"` até $20\%$ acima, `2` = `"MULTA GRAVE"`, preenchendo o motivo com `"VELOCIDADE"` quando diferente de zero). O bit `2` indica infração de rodízio (quando `1`, status `"MULTA MODERADA"` e motivo `"RODIZIO"`). O bit `3` indica horário de pico (`07:00–10:00`, `12:00–13:00` e `17:00–20:00`), preenchendo `"SIM"` ou `"NAO"`.
     - **`REG_QTD_INFRACAO_VEL_RD` (registrador `1`):** total acumulado por velocidade.
     - **`REG_QTD_INFRACAO_RODIZIO_RD` (registrador `2`):** total acumulado por rodízio.
     - **`REG_QTD_INFRACAO_RD` (registrador `3`):** total acumulado de todas as infrações do lote.

Feitas as escritas e leituras necessárias nos registradores do hardware do radar, simulamos a parte do PMV interagindo com os periféricos presentes na Cyclone II por meio das funções `lcd_mostrar_veiculo()` e `leds_mostrar_veiculo()`. A infração por velocidade é sempre mostrada com prioridade; caso não haja infração de velocidade e haja infração de rodízio, exibe-se a infração de rodízio. Optou-se por exibir uma infração por vez na placa porque mostrar as duas exigiria rotinas de *delay* que causaram problemas na execução do sistema.

#### Função `lcd_mostrar_veiculo()`

Organiza as strings em duas linhas de 16 caracteres: na primeira linha escreve `<PLACA> <VEL> km/h` (por exemplo, `ABC1D23  54 km/h`) e na segunda linha o status da multa (como `MULTA MODERADA`). Para atualizar o display são usadas em sequência `LCD_Clear()`, `LCD_Line1()`, `LCD_Show_Text(l1)`, `LCD_Line2()` e `LCD_Show_Text(l2)`.

#### Função `leds_mostrar_veiculo()`

Indica visualmente o status da autuação usando `IOWR_ALTERA_AVALON_PIO_DATA()`:
- **Caso normal (`0`):** acende os LEDs verdes de 0 a 7 (`LED_GREEN_BASE[7:0] = 0xFF`);
- **Multa moderada (`1`):** acende os 4 LEDs vermelhos de 0 a 3 (`LED_RED_BASE[17:0] = 0x0000F`);
- **Multa grave (`2`):** acende todos os 18 LEDs vermelhos, de 0 a 17 (`LED_RED_BASE[17:0] = 0x3FFFF`).

### 3.3 Diagrama de Blocos do Sistema

![Diagrama de blocos da arquitetura integrada do sistema](Relatorio_Final/images/diagrama_blocos_projeto.png)  
*Diagrama de blocos da arquitetura integrada do sistema.*

### 3.4 Demonstração do Sistema

Arquivo `.csv` de entrada utilizado nos testes (`trafego_teste2.csv`):

```csv
placa;velocidade;data_hora
ABC1D23;54;12/11/2026 07:45:10
XYZ9K88;68;12/11/2026 08:12:33
BRA2E19;40;12/11/2026 14:20:05
QWE4R59;120;12/11/2026 18:05:40
JKL7M01;110;12/11/2026 23:50:12
```

Resultado exibido na interface Web após o processamento pela placa DE2:

![Página Web após o funcionamento](Relatorio_Final/images/pag_apos_autuacoes.png)  
*Página Web após o processamento das autuações.*

Nesse teste, o sistema foi configurado com velocidade máxima da via de **60 km/h** e dígito de rodízio **`9`**. Analisando a imagem em conjunto com o `.csv` de entrada, verifica-se que todos os módulos funcionaram conforme esperado:

- **Veículo regular e horário de pico:** `ABC1D23` (54 km/h às 07:45:10) não cometeu nenhuma infração (`SEM MULTA`), mas teve o horário de pico identificado corretamente como `SIM` (intervalo das 07:00 às 10:00). Já `XYZ9K88` (68 km/h às 08:12:33) recebeu `MULTA MODERADA` por `VELOCIDADE`, por estar dentro da margem de até $20\%$ acima do limite (72 km/h), também em horário de pico (`SIM`).
- **Restrição de rodízio:** `BRA2E19` (40 km/h às 14:20:05) estava dentro da velocidade permitida (`SEM MULTA`), porém, como sua placa termina no dígito `9`, o sistema registrou e exibiu uma autuação de `MULTA MODERADA` com motivo `RODIZIO` (e horário de pico `NAO`).
- **Duas infrações simultâneas:** `QWE4R59` (120 km/h às 18:05:40) violou tanto o limite de velocidade (acima de $20\%$) quanto o dígito de rodízio (`9`) em horário de pico (`SIM`). Como esperado, a interface web exibiu as duas autuações separadamente para o mesmo veículo: uma `MULTA GRAVE` por `VELOCIDADE` e uma `MULTA MODERADA` por `RODIZIO`.
- **Contadores acumulados:** Por fim, `JKL7M01` (110 km/h às 23:50:12) recebeu `MULTA GRAVE` por `VELOCIDADE` fora do horário de pico (`NAO`). Os contadores exibidos ao final da tabela fecham exatamente com o lote processado: **3** infrações por excesso de velocidade, **2** infrações por rodízio e **5** infrações no total.

Arquivo `.csv` gerado ao clicar em **"Baixar CSV"** (`relatorio_infracoes.csv`):

```csv
Velocidade da via;60
Digito do rodizio;9
Data da geracao;13/12/2026, 21:09:27

Placa;Velocidade;Data/Hora;Status;Motivo
ABC1D23;54;12/11/2026 07:45:10;SEM MULTA;-
XYZ9K88;68;12/11/2026 08:12:33;MULTA MODERADA;VELOCIDADE
BRA2E19;40;12/11/2026 14:20:05;SEM MULTA;-
BRA2E19;40;12/11/2026 14:20:05;MULTA MODERADA;RODIZIO
QWE4R59;120;12/11/2026 18:05:40;MULTA GRAVE;VELOCIDADE
QWE4R59;120;12/11/2026 18:05:40;MULTA MODERADA;RODIZIO
JKL7M01;110;12/11/2026 23:50:12;MULTA GRAVE;VELOCIDADE
```

---

## 4. Hardware do Radar (`USER_HW` em VHDL)

O periférico `USER_HW` (`USER_HW.vhd`) foi descrito em VHDL e integrado ao processador Nios II por meio da ferramenta Qsys como um componente escravo do barramento *Avalon Memory-Mapped* (Avalon-MM). Sua interface externa opera sincronizada com o sinal de relógio do sistema (`CLK`, de 50 MHz) e possui sinal de reinicialização assíncrono ativo em nível alto (`RST`), sinais de controle de seleção e acesso (`CS`, `ESCREVER` e `LER`), um barramento de endereço de 3 bits (`ADD[2:0]`, endereçado por palavras de 32 bits) e barramentos de dados de escrita (`DADO_ESCRITA[31:0]`) e leitura (`DADO_LEITURA[31:0]`).

Internamente, o circuito digital sintetizado divide-se em três blocos principais: banco de registradores e contadores síncronos, caminho de dados combinacional de classificação e multiplexador de leitura.

### 4.1 Banco de Registradores e Lógica Sequencial

A lógica sequencial é controlada por um processo sensível a `CLK` e `RST`. Quando `RST = '1'`, todos os cinco registradores de entrada e os três registradores de contagem são zerados. Na borda de subida do clock (`rising_edge(CLK)`), caso o periférico esteja selecionado para escrita (`CS = '1'` e `ESCREVER = '1'`), um decodificador sobre o endereço `ADD` armazena a palavra presente em `DADO_ESCRITA` no registrador correspondente, com dois comportamentos especiais de controle em hardware:

- **Reinicialização automática de lote (`ADD = "001"`):** Ao escrever uma nova configuração de via em `REG_VEL_VIA_CARACTERE_RODIZIO_WR`, o circuito zera simultaneamente os três contadores acumulados (`REG_QTD_INFRACAO_VEL_RD`, `REG_QTD_INFRACAO_RODIZIO_RD` e `REG_QTD_INFRACAO_RD`), preparando o hardware para um novo arquivo de tráfego sem exigir comandos extras do software, para que os valores sejam apenas do lote enviado e não de lotes anteriores.
- **Gatilho de contabilização (`ADD = "100"`):** Como o software escreve o carimbo de tempo em `REG_CARIMBO_TEMPO_WR` por último na sequência de cada veículo, os sinais de velocidade medida e placa já se encontram estáveis nos registradores. Nesse mesmo ciclo de clock, comparadores habilitam somadores que incrementam `REG_QTD_INFRACAO_VEL_RD` em 1 (caso a velocidade do veículo seja maior que a velocidade da via) e `REG_QTD_INFRACAO_RODIZIO_RD` em 1 (caso o último dígito da placa seja igual ao dígito restrito). Para o contador geral do lote (`REG_QTD_INFRACAO_RD`), o circuito soma `+2` quando o mesmo veículo comete ambas as infrações simultaneamente, ou `+1` quando ocorre apenas uma ou outra.

### 4.2 Caminho de Dados Combinacional (Classificação)

A avaliação individual de cada veículo ocorre de forma puramente combinacional, atualizando continuamente os bits do sinal `REG_STATUS_RD` a partir dos valores armazenados nos registradores de entrada:

- **Classificador de velocidade (`REG_STATUS_RD[1:0]`):** Compara os 10 bits menos significativos da velocidade medida ($v_{\text{medida}}$, em `REG_VEL_MEDIA_WR[9:0]`) com o limite da via ($v_{\text{via}}$, em `REG_VEL_VIA_CARACTERE_RODIZIO_WR[9:0]`). Para verificar a tolerância de até $20\%$ acima do limite ($v_{\text{medida}} \le 1{,}2 \cdot v_{\text{via}}$) diretamente em hardware digital, sem utilizar unidades de ponto flutuante ou divisores, a inequação foi reescrita em aritmética inteira multiplicando ambos os termos por 5:

$$5 \cdot v_{\text{medida}} \le 6 \cdot v_{\text{via}}$$

  Dessa forma, utilizando apenas multiplicadores e comparadores inteiros sem sinal (`unsigned`), um multiplexador de prioridade atribui `"00"` quando $v_{\text{medida}} \le v_{\text{via}}$ (sem multa), `"01"` quando $v_{\text{medida}} > v_{\text{via}}$ mas satisfaz a inequação acima (multa moderada) e `"10"` quando ultrapassa $20\%$ do limite (multa grave).

- **Comparador de rodízio (`REG_STATUS_RD[2]`):** Compara os 4 bits do dígito configurado para o rodízio (`REG_VEL_VIA_CARACTERE_RODIZIO_WR[13:10]`) diretamente com os 4 bits menos significativos do último caractere da placa (`REG_3CARACTERES_PLACA_INF_WR[3:0]`). Como os dígitos numéricos de `'0'` a `'9'` na tabela ASCII ocupam os códigos hexadecimais de `0x30` a `0x39`, a parte inferior (`[3:0]`) já corresponde exatamente ao valor binário de 0 a 9, dispensando qualquer circuito adicional de conversão ASCII-para-binário.

- **Detector de horário de pico (`REG_STATUS_RD[3]`):** Avalia o valor em segundos armazenado em `REG_CARIMBO_TEMPO_WR` em paralelo por três pares de comparadores, correspondentes às faixas das 07:00 às 10:00 (25 200 a 36 000 s), das 12:00 às 13:00 (43 200 a 46 800 s) e das 17:00 às 20:00 (61 200 a 72 000 s). As saídas das três faixas são combinadas por portas lógicas `AND` e `OR`, resultando em nível lógico `'1'` caso o veículo tenha passado dentro de qualquer um dos intervalos.

### 4.3 Multiplexador de Saída

Por fim, o caminho de leitura para o barramento Avalon-MM é implementado por um multiplexador combinacional controlado pelos bits de endereço `ADD[2:0]`, que direciona para a porta `DADO_LEITURA` o registrador `REG_STATUS_RD` (`"000"`), `REG_QTD_INFRACAO_VEL_RD` (`"001"`), `REG_QTD_INFRACAO_RODIZIO_RD` (`"010"`) ou `REG_QTD_INFRACAO_RD` (`"011"`), entregando zero para os demais endereços não utilizados.

---

## 5. Vídeo de Funcionamento

[![Vídeo de Funcionamento do Sistema](https://img.youtube.com/vi/XtWc3hBAjPQ/0.jpg)](https://youtu.be/XtWc3hBAjPQ)

---

## 6. Conclusão e Ideias para Trabalhos Futuros

Com a integração desse conjunto de ferramentas, foi possível criar um protótipo satisfatório que simula um PMV integrado a um radar de trânsito comunicando-se com uma interface web, aplicando na prática os conhecimentos adquiridos ao longo da disciplina. A experiência construída durante o semestre e os aprendizados obtidos com o desenvolvimento do projeto serão muito úteis no estudo de sistemas embarcados, projetos de circuitos digitais, comunicação entre dispositivos por protocolos das camadas de rede e de aplicação, além de interfaces web, conhecimentos que nos auxiliarão ao longo do restante do curso.

Para **trabalhos futuros**, outras equipes poderão incrementar novas funções de fiscalização de trânsito ao radar, como a medição de peso para veículos pesados. Há também a possibilidade de integrar dois dispositivos FPGA, em que um atue como "sensor" de pista enviando as leituras para o segundo dispositivo responsável pelo radar e pelo PMV, que por sua vez processa as autuações e se comunica com o cliente web, tornando o sistema mais modular e escalável. Há inúmeras possibilidades para expandir o projeto, e esperamos que equipes futuras possam aproveitar a base construída aqui.
