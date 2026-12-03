# ESP32 e sensor PIR

O firmware [PsiClin_PIR.ino](PsiClin_PIR/PsiClin_PIR.ino) usa um ESP32 DevKit clássico e um HC-SR501 para publicar o nível do sensor no MQTT. Ele é compatível com o contrato atual do [backend](../PsiClin-Backend/README.md#sensor-de-presenca-mqtt).


### [Link do Código no Wokwi](https://wokwi.com/projects/482429393055873025)

### [Link das fotos e vídeo](https://drive.google.com/drive/folders/1YLa7TGHoflFyiV-bO7auGJ1JDRmDFVSR?usp=sharing) no Drive do dispositivo físico.


## Ligação

| HC-SR501 | ESP32 |
| --- | --- |
| VCC | 5 V da alimentação da placa |
| GND | GND comum |
| OUT | GPIO 27 |

Confirme o pinout do seu módulo e meça a saída OUT: o GPIO do ESP32 **não tolera 5 V**. Use o jumper H para redisparo e ajuste a sensibilidade e o tempo do sensor. Ao ligar, o firmware descarta as leituras durante 60 segundos de estabilização e aplica um filtro de 300 ms.

## Configuração e gravação

1. Na Arduino IDE, instale o suporte a placas **ESP32 da Espressif Systems** e a biblioteca **PubSubClient**.
2. Abra `PsiClin_PIR/PsiClin_PIR.ino`, selecione a placa ESP32 e a porta serial.
3. Configure `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_HOST` e, caso necessário, `MQTT_USER` e `MQTT_PASSWORD`. Não compartilhe o arquivo com senhas preenchidas.
4. Em `TOPICO_PRESENCA`, substitua `855` pelo ID de uma sala ativa cadastrada no backend. Se `MQTT_TOPIC_PREFIX` for alterado no backend, ajuste também o prefixo do tópico.
5. Grave o firmware e abra o Monitor Serial em **115200 baud**.

O broker precisa estar acessível pelo ESP32 na rede. Em `MQTT_HOST`, use o IPv4 do computador do broker (obtenha-o com `ipconfig` no Windows) ou um hostname acessível, sem `mqtt://`; `localhost` não aponta para o computador quando usado pelo ESP32. Configure o broker para aceitar conexões pela rede e libere a porta TCP 1883 apenas para dispositivos autorizados. No backend, habilite `MQTT_ENABLED=true` e configure a conexão com o mesmo broker. Consulte o [guia do broker](../PsiClin-Backend/docs/mqtt-broker.md).

## Funcionamento e teste

Para a sala 12, o firmware publica texto `1` quando OUT está em HIGH e `0` quando está em LOW no tópico `psiclin/salas/12/presenca`. Envia sem retain, com QoS 0, nas mudanças, a cada 15 segundos e após reconectar. A biblioteca PubSubClient publica em QoS 0; isso é menos confiável que o QoS 1 recomendado no guia do backend.

Com o broker e o backend conectados, acompanhe o tópico usando MQTT Explorer ou `mosquitto_sub`. Após a estabilização, mova-se diante do sensor e observe `1`; depois que a temporização do sensor terminar, observe `0`. Confira também as mensagens no Monitor Serial.

O material complementar usa outro tópico (`psiclin/recepcao/cadeira01/presenca`), retain e um tópico de status. O firmware segue o backend atual, que assina o tópico de salas e ignora mensagens retidas recebidas na inscrição; ele não consome status nem detecta dados antigos. O material também interpreta o sinal como atividade do PIR, enquanto o backend **alterna uma estimativa de ocupação** a cada novo `1` após `0`. Movimento não comprova ocupação, nem saída, direção ou quantidade de pessoas. O backend pode ficar incorreto, inclusive após desconexões ou mensagens perdidas; confira e corrija a estimativa manualmente. A republicação do nível não recupera eventos perdidos e pode alterar a estimativa.

Este exemplo usa MQTT sem criptografia na porta 1883, apenas para uma rede de laboratório autorizada. Configure autenticação e ACL no broker. Para produção, adapte o cliente para TLS com validação do certificado, além de credenciais e restrições de acesso.
