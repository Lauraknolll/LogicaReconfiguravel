let MODO_SIMULACAO = false;
let historico_autuacoes = [];
let cfg_velocidade = "";
let cfg_rodizio = "";

async function enviar_configuracao(ip) 
{
    //Pega a velocidade digitada
    let velocidade = document.getElementById("velocidade").value;

    //Pega o numero digitado
    let numero = document.getElementById("num_rodizio").value;

    //Pega a mensagem pra identificar que é configuração do bloco
    let mensagem = "CFG;" + velocidade + ";" + numero;

    //Guardo para escrever no csv
    cfg_velocidade = velocidade;
    cfg_rodizio = numero;

    if(MODO_SIMULACAO)
    {
        console.log("[SIMULAÇÃO POST -> " + ip + "] Enviando: " + mensagem);
        document.getElementById("velocidade").value = "";
        document.getElementById("num_rodizio").value = "";
        return "OK_SIMULADO";
    }

    //envio a mensagem e aguardo a resposta
    // 2. Uso de try/catch para evitar que um erro de rede trave a função
    try 
    {
        let resposta = await fetch("http://" + ip + "/", {
            method: "POST",
            headers: { "Content-Type": "text/plain" },
            body: mensagem
        });

        document.getElementById("velocidade").value = "";
        document.getElementById("num_rodizio").value = "";

        let textoResposta = await resposta.json();
        return textoResposta;

    } 
    catch (erro) 
    {
        alert("Não foi possível conectar ao IP " + ip);
        console.error(erro);
    }

}

async function enviar_veiculos(ip, linha_veiculo) 
{
    let mensagem = "VEI;" + linha_veiculo;

    if(MODO_SIMULACAO)
    {
        console.log("[SIMULAÇÃO POST -> " + ip + "] Enviando: " + mensagem);
        
        // Simula o tempo de resposta da FPGA (300ms) para ver o envio sequencial
        await new Promise(resolve => setTimeout(resolve, 300));
        
        // Devolve uma resposta falsa só para testar a etapa da tabela e do relatório
        return {
        status: "INFRAÇÃO MODERADA",
        quantidade: 0,
        codigo: "XXXX",
        carimboTempo: "24/11/2026 11:31:05"
    };
    }
    
    try
    {
        let resposta = await fetch("http://" + ip + "/", {
            method: "POST",
            headers: { "Content-Type": "text/plain" },
            body: mensagem
        });
    
        let autuacao = await resposta.json();
        console.log("Resposta do servidor:", autuacao);
        return autuacao;
    }
    catch (erro) 
    {
        alert("Não foi possível conectar ao IP " + ip);
        console.error(erro);
    }
}

function limpar_resultados()
{
    document.getElementById("corpo_tabela").innerHTML = "";
    historico_autuacoes = [];
    document.getElementById("exibir_total").innerText = "";
    document.getElementById("total_vel").innerText = "";
    document.getElementById("total_rod").innerText = "";
    document.getElementById("exibir_cfg_escolhida").innerText = "";
}

function processar_lote()
{
    let ip = document.getElementById("IP").value;
    let arquivo_entrada = document.getElementById("arquivo_csv");

    if(arquivo_entrada.files.length == 0)
    {
        alert("Selecione um arquivo .csv primeiro!");
        return;        
    }

    let arquivo = arquivo_entrada.files[0];
    let leitor = new FileReader();

    // onload define o que fazer quando terminar de ler porque leva alguns milissegundos
    leitor.onload = async function (evento) 
    {
        //limpa a tabela toda vez que carrega um lote novo
        limpar_resultados();
        // o conteúdo fica guardado em evento.target.result
        let conteudo = evento.target.result;
        // splito pelas linhas
        let linhas = conteudo.split(/\r?\n/);

        console.log("Enviando configuração..");
        await enviar_configuracao(ip);

        for(let i = 1; i < linhas.length; i++)
        {
            const pausa = (ms) => new Promise(resolve => setTimeout(resolve, ms));
            // trim remove espaços em branco do começo e do final da string
            let linha_atual = linhas[i].trim();

            //se for a última linha do arquivo
            if(linha_atual == "") continue;

            console.log("Enviando linha " + i + ":" + linha_atual);

            const r = await enviar_veiculos(ip, linha_atual);
            if (!r) { console.log("Resposta inválida, interrompendo."); break; }
            registrar_resultado(linha_atual, r.status1, r.motivo1, r.status2, r.motivo2, r.qtd_infra_vel, r.qtd_infra_rod, r.qtd_infra_lote, r.pico);
            await pausa(2000);   // 2 segundos por veículo
        }

        console.log("Leitura do arquivo concluída!");
    };

    //aqui que efetivamente lê e depois volta lá no onload
    leitor.readAsText(arquivo);
}

function registrar_resultado(linha_veiculo, status1, motivo1, status2, motivo2, qtd_infra_vel, qtd_infra_rod, qtd_infra_lote, pico)
{
    document.getElementById("exibir_cfg_escolhida").innerHTML = "Velocidade da via: " + cfg_velocidade + " km/h | Dígito do rodízio: " + cfg_rodizio;

    //historico_autuacoes.push(linha_veiculo + ";" + status + ";" + motivo);

    let partes = linha_veiculo.split(";");
    let placa = partes[0];
    let velocidade = partes[1];
    let data_hora = partes[2];

    let tbody = document.getElementById("corpo_tabela");

    function adicionar_linha(status, motivo) 
    {
        let nova_linha = document.createElement("tr");
        nova_linha.innerHTML = 
            "<td>" + placa + "</td>" +
            "<td>" + velocidade + "</td>" +
            "<td>" + data_hora + "</td>" +
            "<td>" + status + "</td>" +
            "<td>" + motivo + "</td>" +
            "<td>" + pico + "</td>";

        // Pendura a linha na tela imediatamente
        tbody.appendChild(nova_linha);

        historico_autuacoes.push(linha_veiculo + ";" + status + ";" + motivo);
    }

    adicionar_linha(status1, motivo1);

    if (status2 != "SEM MULTA")
        adicionar_linha(status2, motivo2);

    document.getElementById("exibir_total").innerText = "Total de infrações: " + qtd_infra_lote;
    document.getElementById("total_vel").innerText = "Total de infrações por excesso de velocidade: " + qtd_infra_vel;
    document.getElementById("total_rod").innerText = "Total de infrações por rodízio: " + qtd_infra_rod;
}

function baixar_csv()
{
    //se não tiver autuações no vetor
    if (historico_autuacoes.length == 0)
    {
        alert("Não há resultados para exportar. Envie um lote primeiro.");
        return;
    }

    let cabecalho = "Placa;Velocidade;Data/Hora;Status;Motivo";

    //coloco o cabecalho e junta os elementos do vetor numa string terminada em \n
    let conteudo = "Velocidade da via;" + cfg_velocidade +
                    "\nDigito do rodizio;" + cfg_rodizio +
                    "\nData da geracao;" + new Date().toLocaleString("pt-BR") +
                    "\n\n" + cabecalho + "\n" + historico_autuacoes.join("\n");

    // "\uFEFF" (BOM) faz o Excel abrir os acentos corretamente
    // blob arquivo que só existe na mem do computador
    let blob = new Blob(["\uFEFF" + conteudo], { type: "text/csv;charset=utf-8;" });
    // cria um endereço temporário para ele
    let url = URL.createObjectURL(blob);

    let link = document.createElement("a");
    link.href = url;
    link.download = "relatorio_infracoes.csv";
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);

    URL.revokeObjectURL(url);
}

