# Controle Inteligente de Irrigação com ESP32, MQTT e Node-RED

Sistema de irrigação automática que mede a umidade do solo com um ESP32, liga e desliga uma bomba d'água por conta própria e permite acompanhar e controlar tudo por um painel no Node-RED, usando o protocolo MQTT.

Projeto acadêmico da disciplina **Objetos Inteligentes Conectados**, Universidade Presbiteriana Mackenzie.

<!-- TODO: troque pelo seu print do painel do Node-RED. Salve em docs/img/ -->
![Painel de irrigação no Node-RED](docs/img/painel.png)

## Sumário

- [Como funciona](#como-funciona)
- [Componentes](#componentes)
- [Esquema de ligação](#esquema-de-ligação)
- [Estrutura do repositório](#estrutura-do-repositório)
- [Tópicos MQTT](#tópicos-mqtt)
- [Como executar](#como-executar)
- [Calibração do sensor](#calibração-do-sensor)
- [Modo automático e manual](#modo-automático-e-manual)
- [Solução de problemas](#solução-de-problemas)
- [Segurança](#segurança)
- [Melhorias futuras](#melhorias-futuras)
- [Autor](#autor)

## Como funciona

```mermaid
flowchart LR
    S[Sensor YL-69] -->|sinal analógico| E[ESP32]
    E -->|aciona| R[Módulo relé]
    R -->|liga/desliga| B[Bomba d'água]
    E -->|publica umidade e estado| M[(Broker MQTT)]
    M -->|umidade e estado| N[Painel Node-RED]
    N -->|comandos| M
    M -->|comandos| E
```

1. O ESP32 conecta no Wi-Fi e lê o sensor a cada 2 segundos.
2. Converte a leitura em porcentagem de umidade (0 a 100) e publica no broker MQTT.
3. No **modo automático**, liga a bomba quando a umidade fica abaixo de 30% e desliga quando passa de 45% (histerese, para a bomba não ficar ligando e desligando toda hora).
4. O painel no Node-RED mostra a umidade em tempo real, um gráfico do histórico e o estado da bomba, e permite ligar, desligar ou voltar ao modo automático.

## Componentes

| Componente | Função |
|---|---|
| ESP32 Dev Module | Microcontrolador com Wi-Fi |
| Sensor de umidade de solo YL-69 | Mede a umidade (saída analógica) |
| Mini bomba d'água submersível 3V a 6V | Irriga a planta |
| Módulo relé 1 canal 5V | Interruptor controlado pelo ESP32 |
| Porta-pilhas com pilhas AA | Alimenta a bomba |
| Protoboard e fios jumper | Ligações |
| Cabo USB | Energia e gravação do ESP32 |

O ESP32 **não** alimenta a bomba diretamente, porque o pino não suporta a corrente dela. Por isso a bomba é alimentada pelas pilhas, e o relé é o interruptor.

## Esquema de ligação

**Sensor YL-69 (módulo)**

| Sensor | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| AO | GPIO34 |

**Relé e bomba**

| Relé | Liga em |
|---|---|
| VCC | VIN (5V do USB) do ESP32 |
| GND | GND do ESP32 |
| IN | GPIO26 |
| COM | Positivo (+) das pilhas |
| NO | Fio positivo da bomba |

O fio negativo da bomba vai direto no negativo (-) das pilhas. Usa-se o contato **NO** (normalmente aberto), assim a bomba fica desligada até o ESP32 mandar ligar.

<!-- TODO: adicione uma foto do protótipo e, se quiser, um esquema feito no Fritzing. Salve em docs/img/ -->
![Protótipo montado](docs/img/prototipo.jpg)

## Estrutura do repositório

```
irrigacao-inteligente-esp32/
├── README.md
├── firmware/
│   └── irrigacao_esp32/
│       └── irrigacao_esp32.ino
├── nodered/
│   └── fluxo_nodered_irrigacao.json
└── docs/
    └── img/
```

A Arduino IDE exige que o arquivo `.ino` esteja numa pasta com o mesmo nome dele, por isso o `irrigacao_esp32.ino` fica dentro de `irrigacao_esp32/`.

## Tópicos MQTT

O broker usado é público (`broker.hivemq.com`, porta 1883).

| Tópico | Quem publica | Conteúdo |
|---|---|---|
| `vinicius/irrigacao/umidade` | ESP32 | Umidade em porcentagem (0 a 100) |
| `vinicius/irrigacao/estado` | ESP32 | Texto como `Bomba: LIGADA \| Modo: AUTO` |
| `vinicius/irrigacao/comando` | Node-RED | `LIGAR`, `DESLIGAR` ou `AUTO` |

## Como executar

### 1. Preparar a Arduino IDE

1. Instale a [Arduino IDE 2](https://www.arduino.cc/en/software).
2. No Boards Manager, instale **esp32 by Espressif Systems**.
3. No Library Manager, instale **PubSubClient** (Nick O'Leary).
4. Em Tools, escolha a placa **ESP32 Dev Module** e a porta COM do ESP32.

No Windows, se a porta não aparecer, instale o driver **CP210x** da Silicon Labs (ou CH340, conforme o chip da sua placa).

### 2. Configurar e gravar o firmware

Abra `firmware/irrigacao_esp32/irrigacao_esp32.ino` e edite as linhas do Wi-Fi:

```cpp
const char* WIFI_SSID = "NOME_DA_SUA_REDE";
const char* WIFI_PASS = "SENHA_DA_SUA_REDE";
```

O ESP32 só conecta em redes **2,4 GHz**. Clique em Upload e, depois, abra o Serial Monitor em 115200 baud. Devem aparecer:

```
[WIFI] Conectado. IP: ...
[MQTT] Conectando ao broker... conectado!
[SENSOR] Valor bruto: ... -> Umidade: ... %
```

### 3. Instalar o Node-RED

1. Instale o [Node.js](https://nodejs.org) em uma versão **LTS** (por exemplo, a 22).
2. No terminal (no Windows, use o Prompt de Comando), instale e inicie o Node-RED:

```
npm install -g --unsafe-perm node-red
node-red
```

3. Abra `http://localhost:1880` no navegador.
4. No menu (três barras), vá em **Manage palette**, aba **Install**, e instale **node-red-dashboard**.

### 4. Importar o fluxo e abrir o painel

1. No Node-RED, abra o menu e clique em **Import**.
2. Selecione o arquivo `nodered/fluxo_nodered_irrigacao.json` e clique em **Import**.
3. Clique em **Deploy** (botão vermelho).
4. Abra o painel em `http://localhost:1880/ui`.

O fluxo usa o broker `broker.hivemq.com` na porta 1883. Se você mudar o broker no firmware, mude também no nó do broker do Node-RED (duplo clique em um nó azul de MQTT, depois no lápis ao lado do servidor).

O painel tem:

- **Medidor de umidade do solo** (0 a 100%)
- **Gráfico** do histórico de umidade
- **Estado** da bomba e do modo
- **Chave "Bomba (manual)"** para ligar e desligar
- **Botão "Voltar ao modo AUTO"**

## Calibração do sensor

O valor bruto do YL-69 varia conforme o sensor e o solo. Nas leituras deste protótipo:

| Situação | Valor bruto |
|---|---|
| Sensor no ar (seco) | 4095 |
| Ponta na água | cerca de 1100 |

No firmware, ajuste estas constantes com as suas medidas:

```cpp
int VALOR_SECO    = 4095;
int VALOR_MOLHADO = 1100;
```

Para medir, abra o Serial Monitor e anote o "Valor bruto" com o sensor no ar e depois com a ponta na água ou na terra bem molhada. Não molhe a plaquinha do sensor, só a ponta metálica, e seque depois do teste.

## Modo automático e manual

| Modo | Comportamento |
|---|---|
| Automático | Liga a bomba abaixo de 30% e desliga acima de 45% |
| Manual | A chave do painel liga e desliga a bomba, e o modo automático fica pausado |

O botão "Voltar ao modo AUTO" retoma a regra de 30% e 45%. Os limites ficam em `LIGAR_ABAIXO_DE` e `DESLIGAR_ACIMA_DE` no firmware.

## Solução de problemas

| Sintoma | Causa provável e solução |
|---|---|
| Só aparecem pontinhos no Serial Monitor | O ESP32 não conectou no Wi-Fi. Confira nome, senha e se a rede é 2,4 GHz |
| `falhou (rc=-2)` | O ESP32 está no Wi-Fi, mas não alcança o broker. Veja se a rede tem internet ou troque o broker (por exemplo, `broker.emqx.io`) no firmware e no Node-RED |
| O painel abre, mas a umidade não muda | Broker ou tópicos diferentes entre o Node-RED e o firmware |
| `npm install` falha com `Class extends value undefined` | Versão do Node.js muito nova para o npm do ambiente. Instale uma versão LTS (por exemplo, a 22) |
| Símbolos estranhos no Serial Monitor | A velocidade do monitor é diferente da do `Serial.begin` |
| A bomba liga quando devia desligar | O módulo relé liga com sinal baixo. Inverta `HIGH` e `LOW` no controle do pino da bomba |
| A bomba não faz barulho | Confira os dois fios, as pilhas e se a bomba está submersa. Não a deixe rodando a seco |

## Segurança

- O broker é **público**: qualquer pessoa pode ler ou enviar mensagens nos mesmos tópicos. Use um prefixo único e não publique dados sensíveis.
- **Não envie o nome e a senha do seu Wi-Fi para o GitHub.** O código do repositório usa placeholders. Se já enviou a senha, troque a senha da rede, porque ela continua no histórico do repositório.

## Melhorias futuras

- Sensor de chuva para evitar irrigar em dia chuvoso
- Histórico das leituras em banco de dados e gráficos de longo prazo
- Notificações no celular quando o reservatório estiver baixo
- Broker próprio com autenticação (por exemplo, Mosquitto)
- Sensor capacitivo no lugar do YL-69, que enferruja

## Autor

Vinicius Menezes Felix, Universidade Presbiteriana Mackenzie.

Projeto acadêmico. Se quiser permitir o reuso do código, adicione um arquivo `LICENSE` (por exemplo, MIT).
