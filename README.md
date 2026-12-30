# Três ventiladores de teto com ESP32, RF de 433 MHz, RainMaker e Alexa

O projeto usa um **ESP32 DevKit de 30 pinos**. O ESP32 aprende os tempos dos pulsos recebidos pelo módulo RX e os reproduz pelo módulo TX. O firmware guarda **3 controles com 11 teclas cada**, totalizando 33 comandos independentes na memória não volátil.

[Componentes](#componentes-da-montagem) · [Esquema na protoboard](#montagem-na-protoboard) · [Painel web](#painel-de-configuração) · [Visor OLED](#visor-oled-de-091) · [RainMaker e Alexa](#instalação-e-vínculo-com-a-alexa)

O firmware foi desenvolvido para controles de **código fixo, com modulação ASK/OOK**, que repetem o comando ao segurar o botão. O aprendizado e a retransmissão da luz funcionaram em um ventilador com a versão inicial. A integração com RainMaker e Alexa ainda precisa ser validada nos aparelhos.

## Painel de configuração

O painel permite cadastrar as 33 teclas, verificar o receptor de 433 MHz, trocar a rede Wi-Fi, ajustar o servidor de horário e consultar o RainMaker. O ESP32 hospeda a página completa, que funciona no navegador do celular ou do computador mesmo sem internet.

![Visão geral do painel no computador com as teclas da Sala, a rede Wi-Fi, o relógio e o RainMaker](docs/painel/computador.png)

[Ver a página completa no celular](docs/painel/celular.png) · [Consultar os detalhes técnicos](#detalhes-técnicos-do-painel)

As capturas mostram a página de [Pagina.h](Pagina.h) renderizada no navegador com respostas simuladas do módulo. Os nomes de redes, endereços, horários e estados exibidos são exemplos.

### Como acessar

1. Aguarde o ESP32 terminar de iniciar. Segure **BOOT (GPIO 0) por 3 segundos** e solte. Pressione com o módulo já ligado, fora do aprendizado e do monitor RX.
2. No celular ou computador, conecte-se à rede **RF433-XXXX**. O OLED e o Monitor Serial a 115200 baud mostram o nome e uma senha temporária nova a cada abertura. Permaneça nessa rede mesmo que o celular avise que ela não tem internet.
3. Abra [http://192.168.4.1](http://192.168.4.1) no navegador. Use esse endereço mesmo que o cartão **Wi-Fi** mostre outro IP. O IP do cartão é o que o roteador atribuiu ao ESP32 na rede doméstica.
4. Toque em **Encerrar** ou segure BOOT por mais 3 segundos. O contador no topo mostra o tempo restante. A rede e o servidor são desativados **10 minutos após a abertura**, mesmo com a página em uso. Ao encerrar, o módulo cancela qualquer captura iniciada pelo painel.

> **Primeiro vínculo com o RainMaker.** Se deseja usar a Alexa, conclua o pareamento Bluetooth pelo aplicativo antes de trocar o Wi-Fi pelo painel. Salvar o Wi-Fi durante o pareamento exige confirmação e encerra o BLE. Para voltar ao provisionamento, use `wifi reset` no Monitor Serial. Isso remove a configuração Wi-Fi e reinicia o módulo.

### Aprender teclas e verificar o RX

Escolha **Contr. Sala**, **Contr. Quarto** ou **Contr. Davi**. Os pontos verdes indicam teclas gravadas. Selecione a função, confirme a substituição se já estiver gravada e segure a tecla correspondente no controle físico até aparecer **Tecla gravada**. O prazo é de 10 segundos. Se cancelar ou faltar uma repetição válida, a gravação anterior permanece. A tecla física pode acionar o aparelho durante o aprendizado.

| Aprendizado da velocidade 2 no Quarto | Monitor RX com repetição detectada |
| --- | --- |
| ![A tecla 06 está selecionada e o receptor detectou um quadro candidato](docs/painel/aprendizado.png) | ![Monitor RX com 2.239 bordas, cinco candidatos e padrão repetido](docs/painel/monitor-rx.png) |

O **Monitor RX** permite verificar a recepção sem gravar teclas. Bordas indicam atividade elétrica e podem incluir ruído. **Padrão repetido** indica que o receptor encontrou quadros compatíveis entre si. Use **Cancelar captura** para sair. O painel e o Monitor Serial compartilham uma captura por vez. Para cancelar uma captura iniciada no Serial, envie `cancelar` nele. Durante o monitoramento ou o aprendizado, os pedidos do RainMaker são recusados.

### Wi-Fi, horário e nuvem

| Busca de redes Wi-Fi | Relógio e conexão com o RainMaker |
| --- | --- |
| ![Redes próximas com sinal, canal, proteção e campos para conexão](docs/painel/wifi.png) | ![Relógio em UTC−3 e formulário para salvar o servidor NTP](docs/painel/ntp.png)<br>![Vínculo da conta e estado da conexão MQTT com o RainMaker](docs/painel/rainmaker.png) |

- **Wi-Fi** — Toque em **Buscar redes** para consultar até 16 redes de 2,4 GHz com sinal, canal e proteção. Selecione uma delas ou digite o SSID de uma rede oculta. Informe a senha de 8 a 63 bytes ou marque **Rede aberta**. Em **Testar e salvar rede**, o ESP32 tenta obter um IP por até 20 segundos antes de salvar. Se falhar, retoma a configuração anterior. Ao mudar o canal do rádio, o celular pode precisar voltar à rede RF433. A senha do roteador não é devolvida pela página.
- **Relógio NTP** — Digite um host como `br.pool.ntp.org`, um endereço IPv4 ou `ntp://servidor`. O módulo salva o nome na memória NVS e inicia a sincronização quando houver Wi-Fi. O horário exibido pode continuar válido mesmo se o novo servidor não responder.
- **RainMaker** — O painel consulta a conexão MQTT e o vínculo da conta separadamente. “Não confirmado” indica que o firmware ainda não confirmou o vínculo. O estado MQTT não comprova que a Alexa ou o aparelho receberam determinado comando.

### Detalhes técnicos do painel

Na compilação de referência com Arduino-ESP32 2.0.14, o binário com a página incorporada ocupa **1.916.688 bytes** dos **1.966.080 bytes** de cada partição de aplicação RainMaker. Restam 49.392 bytes. As imagens desta documentação ficam em [docs/painel](docs/painel) e não ocupam a flash do ESP32.

| Componente | Funcionamento |
| --- | --- |
| [Ativação](Configuracao.h) | GPIO 0 em `INPUT_PULLUP`, ativo em nível baixo. Uma pressão contínua gera uma única ação. A liberação tem filtro de 40 ms. |
| [Rede temporária](Painel.cpp) | O ESP32 mantém a interface de estação (STA) e abre um ponto de acesso (SoftAP) com WPA2, senha aleatória de 12 caracteres e limite de um cliente. A senha temporária fica na RAM. |
| [Servidor HTTP](PainelHttp.cpp) | Usa `esp_http_server` na porta 80. O servidor verifica o endereço local, a sub-rede do cliente e o cabeçalho `Host`. A interface usa HTTP local sem TLS. Mantenha a senha de acesso em sigilo. |
| [Página](Pagina.h) | HTML, CSS e JavaScript ficam no firmware. A interface dispensa bibliotecas externas no navegador e uma partição de arquivos. Consulta o estado a cada 1,8 s em repouso e a cada 600 ms durante captura, busca de redes ou teste de conexão. |
| [Processamento](ESP32_433MHz_RF-Commands.ino) | Filas do FreeRTOS levam os pedidos da tarefa HTTP ao `loop()` e devolvem as respostas. O mesmo fluxo de captura atende painel e Serial. |
| [Wi-Fi e persistência](Painel.cpp) | A busca é assíncrona e agrupa redes pelo SSID. O teste usa credenciais em RAM. Após obter IP na rede escolhida, o firmware salva a configuração na flash. O servidor NTP fica na chave `ntp` do namespace NVS `ventilador`, separada das teclas RF. |
| [Integração com a nuvem](Nuvem.cpp) | O painel lê `esp_rmaker_is_mqtt_connected()` e `esp_rmaker_user_node_mapping_get_state()`. O cliente SNTP usa o servidor escolhido e `pool.ntp.org` como alternativa. |

<details>
<summary><strong>Rotas HTTP e ações da interface</strong></summary>

`GET /` entrega a página. O navegador envia as demais operações por `POST /api`, com os cabeçalhos `Content-Type: application/json` e `X-Painel: 1`. O limite do corpo é de **512 bytes**. As respostas da aplicação usam JSON e o campo `erro` informa quando a operação foi recusada.

| Campo `acao` | Parâmetros e resultado |
| --- | --- |
| `estado` | Retorna tempo restante em segundos, captura, mapa de teclas, rede, relógio, MQTT e vínculo. Cada elemento de `teclas` é uma máscara de 11 bits por controle. O bit 0 representa a tecla 1. |
| `aprender` | Recebe `controle` de 1 a 3 e `tecla` de 1 a 11. Uma posição ocupada exige `confirmar` igual a `true`. |
| `monitor` e `cancelar` | Iniciam o diagnóstico ou encerram uma captura aberta pela interface web. |
| `buscar` | Inicia a busca. Ao consultar `estado`, envie a última versão recebida em `consulta` para obter `redes` somente quando houver uma nova lista. |
| `wifi` | Recebe `ssid`, `senha` e `aberta`. Se o pareamento BLE estiver ativo, também exige `confirmar` igual a `true`. |
| `ntp` | Recebe `host` de até 128 caracteres, sem porta ou caminho. O prefixo opcional `ntp://` é removido antes de salvar. |
| `sair` | Encerra o servidor e a rede temporária após responder ao navegador. |

</details>

## Visor OLED de 0,91″

A configuração adotada é **SSD1306 I²C, 128 × 32 pixels**. Os quatro pinos indicam a interface I²C, mas o controlador e a resolução precisam corresponder ao modelo do visor. Um [exemplo de módulo compatível](https://www.waveshare.com/wiki/0.91inch_OLED_Module) aceita 3,3 V. Confira as marcações do seu módulo e faça as ligações com a placa desligada, seguindo os nomes dos pinos.

| OLED | ESP32 Dev Module |
| --- | --- |
| GND | GND |
| VCC | 3V3 |
| SCL ou SCK | GPIO 22 |
| SDA | GPIO 21 |

O visor usa **Adafruit SSD1306**, **Adafruit GFX Library** e **Adafruit BusIO**, disponíveis no Gerenciador de Bibliotecas. O código em [Visor.cpp](Visor.cpp) procura os endereços `0x3C` e `0x3D` na inicialização. Se nenhum responder, a placa mantém o controle por RF, pelo Monitor Serial e pelo RainMaker. Depois de conectar o visor, reinicie a placa.

Em repouso, o OLED mostra a data e a hora local em formato de 24 horas, com atualização a cada segundo. O cabeçalho mantém até quatro barras de sinal Wi-Fi, inclusive durante os comandos. `WiFi -` indica que o ESP32 está desconectado da rede local.

```text
RF 433 MHz    WiFi ▂▄▆
 Aguardando Comando.
 29/12/2026 19:30:05
```

Ao obter um endereço IP, o ESP32 sincroniza o relógio em segundo plano via NTP com o servidor configurado no painel (padrão `br.pool.ntp.org`) e usa `pool.ntp.org` como alternativa. O cliente SNTP repete a consulta periodicamente. O fuso configurado em [Nuvem.cpp](Nuvem.cpp) é o de Salvador, UTC−3 (`FUSO_HORARIO = "BRT3"`).

Antes da primeira sincronização, a linha do relógio indica `Aguardando WiFi...` ou `Sincronizando NTP...`. A recepção dos controles continua funcionando. Se o Wi-Fi cair após a sincronização, o relógio continua contando localmente e volta a consultar o NTP quando a conexão retorna.

Cada resultado fica na tela por **5 segundos**. Um novo comando substitui o resultado anterior e reinicia a contagem. As atualizações do relógio e do Wi-Fi preservam esse prazo. O aprendizado mantém as instruções enquanto aguarda o botão. O monitor RX atualiza os dados a cada segundo até receber `cancelar`.

Exemplo de envio pela nuvem para o segundo ventilador com a luz apagada e em modo ventilador:

```text
TX RainMaker  WiFi ▂▄▆
Contr. Quarto Tec. 9
Velocidade 5
Luz OFF  Vent 5
```

- **TX RainMaker** e **TX Serial** identificam o envio de pulsos ao transmissor. **RX controle** indica uma tecla reconhecida do controle original. Os estados de luz e motor são estimativas.
- **Aprendendo** indica qual tecla pressionar. Quando a gravação termina, o visor mostra o resultado e o número de pulsos.
- `estado` exibe uma linha por ventilador. No OLED, ON e OFF indicam a luz, V indica ventilação e E indica exaustão. O número após V ou E indica a velocidade. `listar` resume quantas teclas foram gravadas. `monitor` mostra a contagem de bordas, os candidatos e o resultado da detecção. Use `cancelar` para encerrar o monitoramento.
- O Monitor Serial mantém as mensagens completas, a lista detalhada, os tempos de pulsos, o QR Code e o link de pareamento. Durante a configuração, o OLED mostra apenas a senha temporária da rede RF433. Mantenha essa senha em sigilo.

Para testar o visor sem acionar os ventiladores, envie `estado` no Monitor Serial. Se a tela estiver apagada, verifique a mensagem de inicialização a 115200 baud. Se aparecer `OLED ausente`, confira a alimentação e as ligações de SDA e SCL. Se houver endereço detectado e a imagem estiver incorreta, confira o modelo do controlador e a resolução.

## Instalação e vínculo com a Alexa

1. Abra [ESP32_433MHz_RF-Commands.ino](ESP32_433MHz_RF-Commands.ino) no Arduino IDE com o pacote Arduino-ESP32 **2.0.14**. Selecione **ESP32 Dev Module**, a porta da placa e **Ferramentas → Partition Scheme → RainMaker**. Use uma placa com pelo menos 4 MB de flash. Essa opção muda o mapa de partições e reserva espaço para as credenciais do RainMaker. Não conte com a preservação das gravações antigas.
2. Grave o firmware e abra o Monitor Serial a **115200 baud**, com final de linha **Nova linha**. Em uma placa sem Wi-Fi configurado, o QR Code aparece no primeiro provisionamento. Envie `qr` para mostrá-lo novamente enquanto o Bluetooth estiver ativo. O código de pareamento muda a cada reinício. Mantenha o QR Code e o link exibido em sigilo.
3. No celular, ative o Bluetooth e conecte-se à rede Wi-Fi de 2,4 GHz. No aplicativo ESP RainMaker Home, escolha o serviço público **ESP RainMaker Classic** se houver escolha de plataforma. Entre na sua conta, toque em **+**, escaneie o QR Code e informe a rede Wi-Fi. Consulte o [guia da Espressif para adicionar dispositivos](https://docs.rainmaker.espressif.com/docs/dev/phone-app/home-app/home-app-device-setup/).
4. Cadastre as teclas pelo [painel de configuração](#painel-de-configuração) ou pelo Monitor Serial seguindo a tabela abaixo. Teste primeiro a tecla 11 e a tecla 1 de cada controle. Antes do primeiro teste da luz pelo aplicativo, envie `enviar 1 11` para deixar motor e luz do primeiro ventilador desligados. Repita com o número de cada ventilador. Esse comando realmente desliga o aparelho.
5. Confira o funcionamento no RainMaker. Para vincular, no aplicativo Alexa abra **Skills e jogos**, procure **ESP RainMaker**, ative a skill, entre com a mesma conta e faça a descoberta. Também é possível usar **Settings → Voice Services → Amazon Alexa** no RainMaker, se disponível. Consulte o [guia de integração da Espressif](https://docs.rainmaker.espressif.com/docs/dev/firmware/fw_usage_guides/voice-assistant-usage/).

O ESP32 publica três grupos com nomes numéricos. Cada um tem um ventilador, uma luz e um interruptor momentâneo chamado **Geral**. Por exemplo, “Alexa, ligue a Luz 2” solicita a luz do segundo ventilador. Para uma frase natural como “Alexa, desligar tudo no quarto”, crie uma rotina que **ligue** o interruptor Geral correspondente. Ele envia OFF ALL uma vez e volta a desligado. A disponibilidade dos controles de velocidade e direção por voz depende da skill e do idioma. Teste essas funções também no aplicativo.

## Indicador de envio

O LED azul da placa pisca por 150 ms quando o ESP32 termina de enviar um comando pelo TX, seja pelo Monitor Serial, pelo RainMaker ou pela Alexa. As seis repetições de rádio geram uma única piscada. A recepção do controle original, o aprendizado, as teclas vazias e os pedidos que dispensam transmissão não acionam o LED.

A piscada confirma que o ESP32 gerou os pulsos no pino do transmissor. O ventilador não confirma a recepção. Para testar, use uma tecla já cadastrada e observe a placa. Se o aparelho responder e o LED não piscar, confira a pinagem do modelo. No arquivo `.ino`, os padrões são `LED_AZUL_PIN = 2`, `LED_ACESO = HIGH` e `PISCADA_MS = 150`. Para um LED ativo em nível baixo, use `LED_ACESO = LOW`.

## Mapa de teclas dos três controles

| Tecla | Botão físico | Ação no RainMaker |
| --- | --- | --- |
| 1 | Alternar luz | Luz ligada ou desligada conforme a estimativa |
| 2 | Ventilador | Direção 0 |
| 3 | Exaustor | Direção 1 |
| 4 | Velocidade 0 | Desligar só o motor |
| 5 | Velocidade 1 | Velocidade 1 |
| 6 | Velocidade 2 | Velocidade 2 |
| 7 | Velocidade 3 | Velocidade 3 |
| 8 | Velocidade 4 | Velocidade 4 |
| 9 | Velocidade 5 | Velocidade 5 |
| 10 | Velocidade 6 | Velocidade 6 |
| 11 | OFF ALL | Ativar Geral desliga o motor e a luz daquele ventilador |

Ligar o motor envia a última velocidade positiva selecionada, inicialmente 1. A direção envia apenas o botão de modo. Nenhum comando de rádio é enviado automaticamente ao ligar a placa. Se faltar a gravação de uma tecla, o Monitor Serial indica qual cadastrar.

### Estado estimado e sincronização

O ventilador não devolve confirmação ao ESP32. Na primeira execução, a estimativa começa com luz e motor desligados e direção de ventilação. Pedidos repetidos para manter a luz no estado estimado não alternam a tecla novamente. O comando serial `enviar C 1` sempre alterna a luz.

O ESP32 acompanha os controles originais automaticamente. Após reconhecer uma tecla cadastrada, atualiza o OLED, o Monitor Serial e o RainMaker sem retransmitir o comando. Velocidade 0 indica motor parado. As velocidades de 1 a 6 indicam motor ligado. OFF ALL desliga luz e motor daquele aparelho.

Com o motor parado, **Ventilador** e **Exaustor** ligam o motor na última velocidade positiva daquele aparelho, inclusive após Velocidade 0 ou OFF ALL. Com o motor ligado, a troca de direção mantém a velocidade atual. A luz permanece como estava. Se o ESP32 ainda desconhece a última velocidade, usa 1 como estimativa inicial.

Após 5 segundos sem novos acionamentos, o firmware salva as estimativas que mudaram na chave `estados` da memória NVS, separada das teclas aprendidas. Ao reiniciar, recupera luz, direção, velocidade e última velocidade positiva dos três ventiladores sem acionar o TX. Uma queda de energia antes da gravação pode perder as últimas alterações. Se os aparelhos também perderem energia ou forem acionados com o ESP32 desligado, confira os estados e use OFF ALL em cada controle para sincronizar luz e motor.

### Histórico de acionamentos

No Monitor Serial a 115200 baud, envie `historico` para ver os últimos 30 eventos dos três aparelhos em ordem cronológica. Use `historico 1` para Sala, `historico 2` para Quarto ou `historico 3` para Davi. O filtro considera os eventos disponíveis no histórico geral. Use `estado` para consultar a estimativa atual no OLED e no Monitor Serial.

```text
[+42s] RX controle | Contr. Quarto - Velocidade 3 | Motor ligado | Ventilador | Velocidade 3 | Luz desligada
[+57s] RX controle | Contr. Quarto - OFF ALL | Motor parado | Ventilador | Velocidade 0 | Luz desligada
```

O tempo em segundos é contado desde a inicialização. Cada linha mostra a origem, a tecla e o estado estimado logo após a ação. O histórico inclui comandos físicos reconhecidos, transmissões concluídas pelo Serial ou RainMaker (incluindo Alexa) e correções da luz sem RF. Fica na RAM e é limpo ao reiniciar. As estimativas salvas permanecem disponíveis.

### Como corrigir e verificar as estimativas

**Para corrigir uma luz invertida sem parar o motor**, abra os detalhes de **Luz 1**, **Luz 2** ou **Luz 3** no RainMaker. Em **Ajuste sem RF**, indique a condição que você vê na lâmpada. Ative se estiver acesa ou desative se estiver apagada. Esse ajuste só corrige a estimativa e não transmite nenhum comando. Para o uso normal, volte ao interruptor principal da luz. Se quiser desligar tanto a luz quanto o motor, **Geral** também restabelece uma referência conhecida.

O receptor acompanha as teclas cadastradas em repouso e durante `monitor`. Basta uma sequência de 32 símbolos válidos e o pulso alto final de um código único. A gravação de uma nova tecla continua exigindo duas cópias. Códigos duplicados são ignorados. Repetições da mesma tecla no mesmo controle com menos de 650 ms de intervalo contam como uma pressão. Toques rápidos, ruído, falta de energia, recepção fora de alcance e o uso do controle durante uma transmissão ou aprendizado podem gerar divergências.

**Teste de sincronização**

1. Confira se a luz e a estimativa coincidem. Use **Ajuste sem RF** se necessário.
2. Pressione a tecla de luz no controle original uma vez. O RainMaker deve acompanhar a mudança. Com o Monitor Serial aberto, procure uma linha com `RX controle | Contr. Sala - Luz`. Não é necessário executar `monitor`.
3. Se a luz estiver acesa, peça à Alexa para ligá-la. A luz deve continuar acesa e o LED azul do TX deve permanecer apagado. Repita o teste com a luz apagada pedindo para desligar.
4. Se não aparecer a linha de RX, teste o controle mais perto do receptor e confira o cadastro com `listar 1`. Durante `monitor` e `aprender` os pedidos da nuvem são recusados. Envie `cancelar` antes de testar pelo aplicativo ou pela Alexa.

## Como usar três controles

Os nomes no OLED e no Monitor Serial ficam em [Controles.h](Controles.h). Os comandos continuam usando os números de 1 a 3. As gravações, o emparelhamento dos aparelhos e os nomes dos dispositivos no RainMaker e na Alexa permanecem os mesmos.

| Ventilador | Aprender a luz | Enviar a luz | Consultar as 11 teclas |
| --- | --- | --- | --- |
| 1 — Contr. Sala | `aprender 1 1` | `enviar 1 1` | `listar 1` |
| 2 — Contr. Quarto | `aprender 2 1` | `enviar 2 1` | `listar 2` |
| 3 — Contr. Davi | `aprender 3 1` | `enviar 3 1` | `listar 3` |

As formas curtas `aprender T`, `enviar T` e `ver T` sempre usam o controle 1, mesmo após `listar 2` ou `listar 3`. Se houver gravações antigas, confirme que correspondem à numeração da tabela antes de usar o aplicativo.

Se a luz já estava na posição 1, confira `listar 1` e teste `enviar 1 1` antes de cadastrar as outras luzes. Cada posição precisa ser aprendida com o controle correspondente. Por exemplo, para cadastrar a última tecla do terceiro ventilador, envie `aprender 3 11` e pressione o botão no controle 3.

## Componentes da montagem

![ESP32 DevKit de 30 pinos com seis conexões destacadas, receptor RF de quatro pinos, transmissor FS1000A e OLED I²C de 0,91 polegada](docs/hardware/componentes.png)

[Abrir a ilustração vetorial dos componentes](docs/hardware/componentes.svg)

A placa do projeto tem **15 pinos de cada lado**. A ilustração usa como referência a [pinagem do DOIT ESP32 DevKit V1 publicada pela CIRCUITSTATE](https://www.circuitstate.com/wp-content/uploads/2022/12/ESP32-DevKit-V1-Pinout-r0.1-CIRCUITSTATE-Electronics.pdf), com a porta USB à esquerda. Na Arduino IDE, a seleção continua sendo **ESP32 Dev Module**. Confira as inscrições da sua placa. Por exemplo, `D27` corresponde ao GPIO 27.

| Peça | Como identificar |
| --- | --- |
| ESP32 DevKit de 30 pinos | Duas fileiras de 15 pinos, porta USB e botões EN e BOOT. |
| Receptor RF 433 MHz | Placa de quatro pinos alimentada em 5 V. O desenho mostra um [exemplo com as duas saídas DATA interligadas](https://blog.eletrogate.com/guia-basico-dos-modulos-tx-rx-rf-433mhz/). O modelo exato do RX precisa ser confirmado. |
| Transmissor RF 433 MHz | [FS1000A](https://powershell.one/doneland_test/components/data/datatransmission/wireless/shortrangedevice/am/ask/ookgeneric/sender/fs1000a/) com três pinos, DATA, VCC e GND. |
| Display OLED de 0,91″ | [Exemplo de SSD1306 I²C de 128 × 32 pixels](https://www.waveshare.com/wiki/0.91inch_OLED_Module) com GND, VCC, SCL e SDA e alimentação compatível com 3,3 V. |

## Montagem na protoboard

Separe uma protoboard de 400 pontos, jumpers, uma fonte regulada de 5 V para o rádio e um cabo USB para a placa. Os módulos ficam ao lado da protoboard e se conectam por jumpers. Assim, todas as fileiras permanecem acessíveis. Monte com o cabo USB e a fonte desconectados.

> **Confira os níveis lógicos antes de ligar.** O esquema supõe que o DATA do RX fornece pulsos de 0 a 5 V e que o TX aceita sinal de 3,3 V. A indicação de 5 V em VCC informa a alimentação do módulo. Confira o nível de DATA separadamente. [Veja como adaptar as ligações](#ligações-dos-módulos-rf-mkf) se o seu kit for diferente.

![Protoboard com o ESP32 DevKit de 30 pinos, RX no GPIO 27 por divisor resistivo, TX no GPIO 26 e OLED nos GPIOs 21 e 22](docs/hardware/protoboard.png)

[Ampliar o esquema em PNG](docs/hardware/protoboard.png) · [Abrir o esquema vetorial em SVG](docs/hardware/protoboard.svg)

### Alimentação e terra

1. Ligue o positivo da fonte regulada de 5 V ao trilho **+ superior** (vermelho) e o negativo ao trilho **− superior**. Ligue VCC e GND dos dois módulos RF a esses trilhos.
2. Una os dois trilhos **−** com o jumper preto à esquerda e ligue o GND do ESP32 ao trilho **− inferior**. Confira a continuidade de cada trilho com a alimentação desligada. Se houver uma interrupção no meio, interligue os dois segmentos do mesmo trilho.
3. Ligue o pino **3V3** do ESP32 ao trilho **+ inferior** (laranja no desenho). Use esse trilho para o VCC do OLED e o trilho **− inferior** para o GND do OLED. **Mantenha os dois trilhos positivos separados**, mesmo que ambos sejam vermelhos na sua protoboard.
4. O ESP32 recebe alimentação pela USB. Deixe **VIN** livre nesta montagem. Conecte as fontes somente depois de conferir os sinais abaixo.

### Posição dos fios e resistores

Na orientação do desenho, cada coluna numerada tem dois grupos independentes de cinco furos. **A–E** ficam interligados acima da canaleta e **F–J** ficam interligados abaixo dela. Um fio que passa sobre um trilho só faz contato onde há um terminal marcado.

| Ligação | De | Para |
| --- | --- | --- |
| Saída do RX | Um DATA confirmado do receptor | A6. Deixe o outro DATA livre. |
| R1 de 2,2 kΩ | D6 | G6, atravessando a canaleta |
| R2 de 3,3 kΩ | H6 | H11 |
| Terra do divisor | J11 | Trilho − inferior |
| Entrada do ESP32 | J6, junção de R1 e R2 | D27 (GPIO 27) |
| Saída do ESP32 | D26 (GPIO 26) | J19 |
| Ponte do TX | F19 | E19, atravessando a canaleta |
| Entrada do TX | A19 | DATA do FS1000A |
| Relógio I²C | D22 (GPIO 22) | SCL do OLED |
| Dados I²C | D21 (GPIO 21) | SDA do OLED |

Com o nível alto de DATA em 5 V, a tensão prevista em J6 é `5 × 3,3 / (2,2 + 3,3) = 3,0 V`. **Se a saída do RX já for de 3,3 V**, omita os dois resistores e o jumper de J11. Ligue DATA diretamente ao GPIO 27, sem passar por A6.

## Ligações dos módulos RF MKF

Com a alimentação desligada, identifique os pinos pelas marcações de cada módulo. Os dois módulos informados têm alimentação de 5 V. Use uma fonte regulada e ligue os terras em comum.

O transmissor de três pinos está identificado como **FS1000A**. Há [versões de 315 e 433 MHz](https://powershell.one/doneland_test/components/data/datatransmission/wireless/shortrangedevice/am/ask/ookgeneric/sender/fs1000a/). Confira se a inscrição na cápsula metálica do ressonador indica 433 MHz. A frequência do transmissor é fixa.

A placa de quatro pinos provavelmente é o RX. O modelo ainda precisa ser confirmado. Em [kits semelhantes de 433 MHz](https://blog.eletrogate.com/guia-basico-dos-modulos-tx-rx-rf-433mhz/), os dois pinos centrais do RX compartilham a mesma saída DATA.

Se VCC e GND estiverem nas extremidades, desconecte completamente o RX e meça a resistência entre os dois pinos centrais. Uma leitura próxima de 0 Ω indica que estão interligados. Isso por si só não identifica a função nem a tensão. Confirmado o padrão de DATA duplicado, use apenas um dos pinos e deixe o outro livre. Se a leitura for diferente ou a disposição dos pinos mudar, confira as trilhas e o modelo antes de conectar qualquer um deles ao ESP32.

| Pino | Conexão |
| --- | --- |
| VCC do RX e do TX | 5 V |
| GND do RX e do TX | GND do ESP32 e da fonte de 5 V |
| DATA do RX | Entrada GPIO 27, com adaptação de nível se necessário |
| DATA do TX | Saída GPIO 26, com adaptação de nível se necessário |

**Não aplique 5 V ao GPIO do ESP32.** Confira o nível alto de DATA do receptor na documentação do módulo ou com um osciloscópio, com o DATA desconectado do ESP32. Um multímetro pode mostrar apenas a média dos pulsos. Consulte a [tabela 5-4 da ficha técnica do ESP32](https://documentation.espressif.com/esp32_datasheet_en.pdf).

Se o RX fornecer pulsos de 0 a 5 V, use este divisor para obter aproximadamente 3,0 V no nível alto.

```text
DATA do RX ── 2,2 kΩ ──┬── GPIO 27
                       │
                     3,3 kΩ
                       │
                      GND
```

Se DATA já fornecer pulsos de 0 a 3,3 V, ligue-o diretamente ao GPIO 27. O divisor reduziria o sinal para cerca de 2 V e poderia impedir a leitura.

No sentido de transmissão, ligue o GPIO 26 diretamente ao DATA do TX apenas se a entrada aceitar lógica de 3,3 V e não aplicar 5 V ao GPIO. Se precisar de lógica de 5 V, use um conversor de nível, por exemplo um [74AHCT125](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf) alimentado em 5 V, com a entrada A no GPIO 26, a saída Y no DATA do TX e o respectivo pino de habilitação /OE em GND.

## Primeiro teste

1. Confira a configuração de placa e a partição **RainMaker** conforme a seção de instalação.
2. Grave o firmware e abra o Monitor Serial em **115200 baud** com final de linha **Nova linha**.
3. Para cadastrar a luz do segundo ventilador, envie `aprender 2 1`. Pressione e segure o botão da luz no controle 2 até receber a confirmação. Solte o botão. O controle original também pode acionar o ventilador durante o teste.
4. Envie `ver 2 1` para conferir as durações em microssegundos. Reinicie o ESP32 e envie `listar 2` para confirmar que a tecla 1 continua gravada.
5. Com o controle original em repouso, envie `enviar 2 1` e confira se apenas o segundo ventilador responde. A mensagem de transmissão concluída indica apenas que o ESP32 terminou de gerar os pulsos.
6. Repita o procedimento para o terceiro ventilador e para as demais teclas. Se o controle enviar o estado completo do aparelho, a reprodução poderá alterar várias funções de uma vez.

Nos comandos abaixo, `C` é o controle (1 a 3) e `T` é a tecla (1 a 11).

| Comando | Resultado |
| --- | --- |
| `monitor` | Mostra a atividade do RX a cada segundo. Continua registrando acionamentos sem cadastrar teclas nem transmitir. |
| `aprender C T` | Aguarda até 10 segundos. Substitui apenas a tecla indicada após confirmar a repetição de um comando. |
| `cancelar` | Encerra o monitor ou interrompe o aprendizado sem gravar. |
| `ver C T` | Exibe os tempos gravados, começando pelo nível alto. |
| `enviar C T` | Envia seis quadros ao todo. Se houver dois finais diferentes, repete o par três vezes. |
| `listar C` | Mostra as 11 teclas do controle escolhido e quantas já foram gravadas. |
| `listar` | Mostra os três controles, agrupados por ventilador. |
| `estado` | Exibe a estimativa de motor, luz, direção e velocidade dos três aparelhos. |
| `historico` ou `historico C` | Lista os últimos 30 eventos desde a inicialização, com filtro opcional por controle. |
| `qr` | Repete o QR Code durante o provisionamento BLE. |
| `wifi reset` | Redefine o Wi-Fi da placa e reinicia para configurar a rede novamente. |
| `ajuda` | Exibe o resumo dos comandos. |

## Como verificar a recepção sem gravar uma tecla

Envie `monitor` no Monitor Serial. Observe alguns segundos sem tocar no controle, depois segure a tecla por um segundo e solte. Repita para conferir se a indicação aparece quando você pressiona o botão.

| Mensagem | Interpretação |
| --- | --- |
| `Sem atividade` | O GPIO 27 não detectou nenhuma mudança de nível nesse intervalo. |
| `Atividade sem repeticao confirmada` | Houve mudanças de nível. Podem ser ruído, interferência ou um comando que o firmware ainda não reconhece. |
| `QUADRO COMPATIVEL` | Pelo menos um quadro apresentou 66 pulsos com os tempos esperados para os 32 pares de dados e o pulso final. Isso indica recepção compatível com a amostra, sem identificar a origem do sinal. |
| `PADRAO REPETIDO` | Dois quadros passaram pela validação. A amostra deste ventilador produziu 66 pulsos por quadro. |

Ao iniciar o monitor, confira se aparece `Janela do ventilador 1000 ms.`. Tanto no monitor quanto no aprendizado, o firmware guarda o último quadro compatível de 66 pulsos por até um segundo. O próximo quadro compatível deve repetir os 32 símbolos e ter uma pausa semelhante. Pulsos de ruído e quadros incompletos podem ocorrer entre eles. Se chegar outra tecla compatível, ela substitui a referência. Uma perda de dados na fila invalida a referência. Para os demais formatos, a validação continua exigindo quadros consecutivos.

Os contadores de bordas e quadros candidatos recomeçam a cada segundo. O monitor mantém a comparação entre quadros de intervalos consecutivos. A contagem de bordas não mede a intensidade do sinal. Envie `cancelar` para sair antes de usar `aprender 1`.

Quando há candidatos sem repetição confirmada, a segunda linha mostra quantos correspondem ao perfil do ventilador e quantas comparações o firmware conseguiu fazer. Ela inclui o tamanho e a pausa de um exemplo, com preferência por comparações de quadros de 66 pulsos.

- `Comparacoes 0` significa que nenhum candidato do intervalo tinha uma referência disponível. Confira se o segundo quadro compatível chegou dentro de um segundo.
- `Tamanhos diferentes` indica quantos pulsos chegaram em cada quadro do exemplo.
- `Diferenca no pulso` mostra a primeira duração fora da tolerância, contando a partir de 1, e os dois tempos em microssegundos. Outras diferenças podem ocorrer no mesmo par.

Para diagnosticar uma tecla, compare dois segundos em repouso com três segundos pressionando apenas essa tecla. Guarde as duas linhas de cada intervalo. O monitor não altera as posições gravadas.

## Como interpretar os 132 pulsos

Na amostra recebida, dois quadros consecutivos tinham os mesmos 32 pares de dados, com cerca de 1 ms por par. O último pulso alto durou 279 µs no primeiro quadro e 684 µs no segundo, seguido em ambos por uma pausa de 7.837 µs. A função desse pulso final ainda é desconhecida.

Quando os 32 pares seguem o mesmo padrão de pulsos curtos e longos e as pausas são semelhantes, o firmware aceita essa diferença no final e salva os dois quadros na ordem recebida. Para a tecla 1 do controle 2, a confirmação nesse caso é

```text
Contr. Quarto, tecla 1 gravada com 132 pulsos. Pode soltar o botao.
Dois quadros de 66 pulsos. Finais preservados.
```

Se os quadros forem semelhantes até o final, o firmware continua salvando um único quadro com os tempos médios. Com 132 pulsos por tecla, 33 gravações ocupam 8.712 bytes de dados, além dos metadados da [memória NVS](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32/api-reference/storage/nvs_flash.html). A partição NVS da compilação de referência tem 20 KiB. O espaço livre na placa depende de outros dados já gravados.

## Se o aprendizado expirar

- **Zero bordas** indica que o GPIO não detectou mudanças de nível. Confira o DATA do RX, o GND comum, a alimentação e o GPIO configurado.
- **Há bordas, mas nenhum quadro candidato**. Verifique a polaridade do RX e procure uma pausa recorrente na amostra bruta. O ruído também pode produzir bordas mesmo sem o controle.
- **Há candidatos, mas a captura falha**. Tente variar a distância do controle ao RX. Compare amostras do mesmo botão. A amostra exibida após o tempo limite pode conter ruído e nunca é gravada.

No arquivo `.ino`, ajuste `RX_PIN`, `TX_PIN`, `RX_INVERTIDO` e `REPETICOES` conforme a montagem. Em [Pulsos.h](Pulsos.h), o algoritmo considera uma pausa em nível baixo de pelo menos 3.500 µs como separador. Aceita quadros de 16 a 256 pulsos, com durações de 80 a 32.767 µs. Precisa observar a próxima subida para medir a pausa final. O [periférico RMT](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32/api-reference/peripherals/rmt.html) gera os pulsos do TX com resolução de 1 µs.

## Verificação local

Com o Arduino CLI no PATH, execute na pasta do projeto.

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=rainmaker --build-path .\build-verificacao .
```

Para testar a captura com a amostra real e sinais sintéticos, a pressão prolongada do BOOT e a validação do endereço NTP, execute os comandos abaixo no Developer PowerShell do Visual Studio após a compilação acima.

```powershell
cl /nologo /W4 /EHsc /std:c++14 /Fo:build-verificacao\captura.obj /Fe:build-verificacao\captura.exe testes\captura.cpp
.\build-verificacao\captura.exe
```
