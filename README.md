# Três ventiladores de teto com ESP32, RF de 433 MHz, RainMaker e Alexa

O ESP32 Dev Module aprende os tempos dos pulsos recebidos pelo módulo RX e os reproduz pelo módulo TX. O firmware guarda **3 controles com 11 teclas cada**, totalizando 33 comandos independentes na memória não volátil.

O firmware foi desenvolvido para controles de **código fixo, com modulação ASK/OOK**, que repetem o comando ao segurar o botão. O aprendizado e a retransmissão da luz funcionaram em um ventilador com a versão inicial. A integração com RainMaker e Alexa ainda precisa ser validada nos aparelhos.

## Visor OLED de 0,91″

A configuração adotada é **SSD1306 I²C, 128 × 32 pixels**. Os quatro pinos indicam a interface I²C, mas o controlador e a resolução precisam corresponder ao modelo do visor. Um [exemplo de módulo compatível](https://www.waveshare.com/wiki/0.91inch_OLED_Module) aceita 3,3 V. Confira as marcações do seu módulo e faça as ligações com a placa desligada, seguindo os nomes dos pinos.

| OLED | ESP32 Dev Module |
| --- | --- |
| GND | GND |
| VCC | 3V3 |
| SCL ou SCK | GPIO 22 |
| SDA | GPIO 21 |

O visor usa **Adafruit SSD1306**, **Adafruit GFX Library** e **Adafruit BusIO**, disponíveis no Gerenciador de Bibliotecas. O código em [Visor.cpp](Visor.cpp) procura os endereços `0x3C` e `0x3D` na inicialização. Se nenhum responder, a placa mantém o controle por RF, pelo Monitor Serial e pelo RainMaker. Depois de conectar o visor, reinicie a placa.

Em repouso, o OLED exibe **Aguardando Comando.** e a força do sinal Wi-Fi em dBm. O cabeçalho mostra até quatro barras também durante os comandos. A leitura é atualizada a cada segundo. Quanto mais próximo de zero o valor negativo, mais forte o sinal. Por exemplo, −55 dBm indica um sinal mais forte que −75 dBm. `WiFi -` indica ausência de conexão com a rede local. O indicador não mede o sinal RF de 433 MHz nem confirma a disponibilidade da Alexa.

Cada resultado fica na tela por **5 segundos**. Um novo comando substitui o resultado anterior e reinicia a contagem. Atualizações do Wi-Fi não reiniciam esse prazo. O aprendizado mantém as instruções enquanto aguarda o botão. O monitor RX atualiza os dados a cada segundo até receber `cancelar`.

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
- O Monitor Serial mantém as mensagens completas, a lista detalhada, os tempos de pulsos, o QR Code e o link de pareamento. Nenhuma credencial é exibida no OLED.

Para testar o visor sem acionar os ventiladores, envie `estado` no Monitor Serial. Se a tela estiver apagada, verifique a mensagem de inicialização a 115200 baud. Se aparecer `OLED ausente`, confira a alimentação e as ligações de SDA e SCL. Se houver endereço detectado e a imagem estiver incorreta, confira o modelo do controlador e a resolução.

## Instalação e vínculo com a Alexa

1. Abra [ESP32_433MHz_RF-Commands.ino](ESP32_433MHz_RF-Commands.ino) no Arduino IDE com o pacote Arduino-ESP32 **2.0.14**. Selecione **ESP32 Dev Module**, a porta da placa e **Ferramentas → Partition Scheme → RainMaker**. Use uma placa com pelo menos 4 MB de flash. Essa opção muda o mapa de partições e reserva espaço para as credenciais do RainMaker. Não conte com a preservação das gravações antigas.
2. Grave o firmware e abra o Monitor Serial a **115200 baud**, com final de linha **Nova linha**. Em uma placa sem Wi-Fi configurado, o QR Code aparece no primeiro provisionamento. Envie `qr` para mostrá-lo novamente enquanto o Bluetooth estiver ativo. O código de pareamento muda a cada reinício. Mantenha o QR Code e o link exibido em sigilo.
3. No celular, ative o Bluetooth e conecte-se à rede Wi-Fi de 2,4 GHz. No aplicativo ESP RainMaker Home, escolha o serviço público **ESP RainMaker Classic** se houver escolha de plataforma. Entre na sua conta, toque em **+**, escaneie o QR Code e informe a rede Wi-Fi. Consulte o [guia da Espressif para adicionar dispositivos](https://docs.rainmaker.espressif.com/docs/dev/phone-app/home-app/home-app-device-setup/).
4. Cadastre as teclas com o Monitor Serial seguindo a tabela abaixo. Teste primeiro a tecla 11 e a tecla 1 de cada controle. Antes do primeiro teste da luz pelo aplicativo, envie `enviar 1 11` para deixar motor e luz do primeiro ventilador desligados. Repita com o número de cada ventilador. Esse comando realmente desliga o aparelho.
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

Para testar a captura com a amostra real e sinais sintéticos, execute os comandos abaixo no Developer PowerShell do Visual Studio após a compilação acima.

```powershell
cl /nologo /W4 /EHsc /std:c++14 /Fo:build-verificacao\captura.obj /Fe:build-verificacao\captura.exe testes\captura.cpp
.\build-verificacao\captura.exe
```
