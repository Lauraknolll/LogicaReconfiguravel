let MODO_SIMULACAO = false;
let historico_autuacoes = [];

async function enviar_configuracao(ip) 
{
    //Pega a velocidade digitada
    let velocidade = document.getElementById("velocidade").value;

    //Pega o numero digitado
    let numero = document.getElementById("num_rodizio").value;

    //Pega a mensagem pra identificar que é configuração do bloco
    let mensagem = "CFG;" + velocidade + ";" + numero;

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
        // o conteúdo fica guardado em evento.target.result
        let conteudo = evento.target.result;
        // splito pelas linhas
        let linhas = conteudo.split(/\r?\n/);

        console.log("Enviando configuração..");
        await enviar_configuracao(ip);

        for(let i = 1; i < linhas.length; i++)
        {
            // trim remove espaços em branco do começo e do final da string
            let linha_atual = linhas[i].trim();

            //se for a última linha do arquivo
            if(linha_atual == "") continue;

            console.log("Enviando linha " + i + ":" + linha_atual);

            const { status, qtd_infra_vel, qtd_infra_rod, qtd_infra_lote } = await enviar_veiculos(ip, linha_atual);
            registrar_resultado(linha_atual, status, qtd_infra_vel, qtd_infra_rod, qtd_infra_lote);
        }

        console.log("Leitura do arquivo concluída!");
    };

    //aqui que efetivamente lê e depois volta lá no onload
    leitor.readAsText(arquivo);
}

function registrar_resultado(linha_veiculo, status, qtd_infra_vel, qtd_infra_rod, qtd_infra_lote)
{
    historico_autuacoes.push(linha_veiculo + ";" + status);

    let partes = linha_veiculo.split(";");
    let placa = partes[0];
    let velocidade = partes[1];
    let data_hora = partes[2];

    let tbody = document.getElementById("corpo_tabela");
    let nova_linha = document.createElement("tr");

    nova_linha.innerHTML = 
        "<td>" + placa + "</td>" +
        "<td>" + velocidade + "</td>" +
        "<td>" + data_hora + "</td>" +
        "<td>" + status + "</td>";

    // Pendura a linha na tela imediatamente
    tbody.appendChild(nova_linha);

    document.getElementById("exibir_total").innerText = "Total de infrações: " + qtd_infra_lote;
    document.getElementById("total_vel").innerText = "Total de infrações por excesso de velocidade: " + qtd_infra_vel;
    document.getElementById("total_rod").innerText = "Total de infrações por rodízio: " + qtd_infra_rod;
}

