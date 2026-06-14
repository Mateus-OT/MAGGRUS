#include <Arduino.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <PS4Controller.h>

// ============================ Configurações ===================================

// --- CONFIGURAÇÕES DE HARDWARE ---
#define I2C_ADDRESS      0x3C
#define SCREEN_WIDTH     128
#define SCREEN_HEIGHT    64
#define OLED_RESET       -1
#define OLED_SDA_PIN     21
#define OLED_SCL_PIN     22
#define LED_BUILTIN      2
#define SERVO1_PIN       25
#define SERVO2_PIN       26
#define IMA_PIN          5
#define NUM_ESTADOS      7
#define NUM_EVENTOS      8
#define NUM_PONTOS       20

// ==============Variáveis globais==================
Servo servo1;
Servo servo2;

int angulo = 90;   // inicia no centro
int vel    = 95;   // posição neutra do servo2
int altura = 0;
int passo  = 0;
int ima = 1;
bool ultimoEstadoQuadrado = false;

Adafruit_SH1106G display = Adafruit_SH1106G(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

bool ps4Connected = false;

int ponto_atual = 0;
float altura_atual = 0.00;

SemaphoreHandle_t move = NULL;
SemaphoreHandle_t ativaAdicao = NULL;
SemaphoreHandle_t ativaEdicao = NULL;

// ---- Flags de borda (anterior) para cada botão ----
bool triangulo_ant = false;
bool quadrado_ant  = false;
bool xis_ant       = false;
bool bolinha_ant   = false;
bool l1_ant        = false;
bool r1_ant        = false;
bool up_ant        = false;
bool down_ant        = false;

// ---- Enumerações de estados ----
enum {
    MENU_P,
    MANUAL,
    AUTO,
    MENU_S,
    ADICAO,
    EDICAO,
    EXCLUIR
}estados;

// ---- Enumerações de eventos ----
enum {
    TRIANGULO,
    QUADRADO,
    XIS,
    BOLINHA,
    SETA_C,
    SETA_B,
    L1,
    R1,
    UP,
    DOWN
}eventos;

// ---- Enumerações de ações ----
enum {
    NENHUMA_ACAO,
    A01,
    A02,
    A03,
    A04,
    A05,
    A06,
    A07,
    E01,
    E02,
    E03,
    M01
}acoes;


int pontos[NUM_PONTOS][3];
int maior_ponto = -1;
int atual = 0;

// ---- Variáveis da máquina de estados ----
int acaoAtual      = NENHUMA_ACAO;
int estadoAtual    = MENU_P;
int estadoAnterior = MENU_P;

int acao_MTransicao[NUM_ESTADOS][NUM_EVENTOS];
int prox_estado_MTransicao[NUM_ESTADOS][NUM_EVENTOS];

// ====================================================================
// Protótipos (evita erros de "declared before use")
// ====================================================================
void updateDisplay(int estado);
void init_maquina();
int  obter_Acao(int estado, int evento);
int  obter_Estado(int estado, int evento);
int  checa_botao(int evento);
void modoManual();
void modoAutomatico();
void filaEventos(int evento);
void executar_Acao();

// ====================================================================
// DISPLAY
// ====================================================================
void updateDisplay(void *p)
{
    for (;;)
    {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.print("Maggrus");

    display.setCursor(0, 10);
    display.println("---------");

    switch (estadoAtual)
    {
        case MENU_P:
            display.setCursor(12, 20);
            display.print(": Modo manual");
            display.drawTriangle(0, 30, 10, 30, 5, 20, SH110X_WHITE);

            display.setCursor(12, 32);
            display.print(": Modo automatico");
            display.drawRect(0, 32, 10, 10, SH110X_WHITE);

            display.setCursor(12, 44);
            display.print(": Selecao de pontos");
            display.drawLine(0, 44, 10, 54, SH110X_WHITE);
            display.drawLine(10, 44, 0, 54, SH110X_WHITE);
            break;

        case MANUAL:
            display.setCursor(0, 20);
            display.print("Modo manual");
            display.setCursor(0, 32);
            display.print("Velocidade: ");
            display.print(vel);

            display.setCursor(0, 44);
            display.print("Angulo: ");
            display.print(angulo);
            break;

        case AUTO:
            display.setCursor(0, 20);
            display.print("Modo automatico");
            display.setCursor(0, 32);
          
            if (maior_ponto == -1){
              display.print("nao tem pontos");
              break;
            }
            if (checa_botao(L1)&& ponto_atual < maior_ponto){
              ponto_atual +=1;
            }else if(checa_botao(R1) && ponto_atual > 0){
              ponto_atual -= 1;
            }
            display.print("Ponto atual: P");
            display.print(ponto_atual+1);

            display.setCursor(0, 44);
            display.print("an: "); 
            display.print(pontos[ponto_atual][1]);
            display.print(" alt: ");
            display.print(pontos[ponto_atual][0]);

            break;

        case MENU_S:
            display.setCursor(0, 20);
            display.print("Menu de selecao");
            display.setCursor(0, 32);
          
            if (maior_ponto == -1){
              display.print("nao tem pontos");
              break;
            }
            if (checa_botao(L1)&& ponto_atual < maior_ponto){
              ponto_atual +=1;
            }else if(checa_botao(R1) && ponto_atual > 0){
              ponto_atual -= 1;
            }
            display.print("Ponto atual: P");
            display.print(ponto_atual+1);

            display.setCursor(0, 44);
            display.print("an: "); 
            display.print(pontos[ponto_atual][1]);
            display.print(" alt: ");
            display.print(pontos[ponto_atual][0]);

            break;

        case ADICAO:
              display.setCursor(0, 20);
              display.print("Modo: Adicao");
            if (maior_ponto >= NUM_PONTOS){
              display.setCursor(0, 32);
              display.print("Limite de pontos, ");
              display.print(maior_ponto);
              display.print(" pontos.");
            }
            else
            {
              display.setCursor(0, 32);
              display.print(maior_ponto + 1);
              display.print(" pontos de ");
              display.print(NUM_PONTOS);

              display.setCursor(12, 44);
              display.print(": Adicionar ponto");
              display.setCursor(0, 44);
              display.drawLine(0, 44, 10, 54, SH110X_WHITE);
              display.drawLine(10, 44, 0, 54, SH110X_WHITE);
            }

            break;


        case EDICAO:
            display.setCursor(0, 20);
            display.print("Modo: Edicao");
            break;

        case EXCLUIR:
            display.setCursor(0, 20);
            display.print("Modo: Exclusao");
            break;
    }

    display.setCursor(0, 56);
    if (!ps4Connected)
        display.print("Desconectado");
    else
        display.print("Conectado");

    display.display();
    }
}

// ====================================================================
// MÁQUINA DE ESTADOS
// ====================================================================
void init_maquina()
{
    // Inicializa tudo com "sem ação / fica no mesmo estado"
    for (int i = 0; i < NUM_ESTADOS; i++)
    {
        for (int j = 0; j < NUM_EVENTOS; j++)
        {
            acao_MTransicao[i][j]       = NENHUMA_ACAO;
            prox_estado_MTransicao[i][j] = i;
        }
    }

    // ---- Transições ----
    prox_estado_MTransicao[MENU_P][TRIANGULO] = MANUAL;
    acao_MTransicao[MENU_P][TRIANGULO]        = A02;

    prox_estado_MTransicao[MENU_P][QUADRADO]   = AUTO;    // corrigido: era QUADRADO→AUTO
    acao_MTransicao[MENU_P][QUADRADO]          = A03;

    prox_estado_MTransicao[MANUAL][BOLINHA]   = MENU_P;
    acao_MTransicao[MANUAL][BOLINHA]          = A01;

    prox_estado_MTransicao[AUTO][BOLINHA]     = MENU_P;
    acao_MTransicao[AUTO][BOLINHA]            = A01;

    prox_estado_MTransicao[AUTO][XIS]         = AUTO;
    acao_MTransicao[AUTO][XIS]                = M01;

    prox_estado_MTransicao[MENU_P][XIS]       = MENU_S;
    acao_MTransicao[MENU_P][XIS]              = A04;

    prox_estado_MTransicao[MENU_S][BOLINHA]   = MENU_P;
    acao_MTransicao[MENU_S][BOLINHA]          = A01;

    prox_estado_MTransicao[MENU_S][TRIANGULO] = ADICAO;
    acao_MTransicao[MENU_S][TRIANGULO]        = A05;

    prox_estado_MTransicao[ADICAO][XIS]       = MENU_S;
    acao_MTransicao[ADICAO][XIS]              = E01;

    prox_estado_MTransicao[ADICAO][BOLINHA]   = MENU_S;
    acao_MTransicao[ADICAO][BOLINHA]          = A04;

    prox_estado_MTransicao[MENU_S][QUADRADO]  = EDICAO;
    acao_MTransicao[MENU_S][QUADRADO]         = A06;

    prox_estado_MTransicao[EDICAO][BOLINHA]   = MENU_S;
    acao_MTransicao[EDICAO][BOLINHA]          = A04;

    prox_estado_MTransicao[EDICAO][XIS]       = MENU_S;
    acao_MTransicao[EDICAO][XIS]              = E02;

    prox_estado_MTransicao[MENU_S][XIS]       = EXCLUIR;
    acao_MTransicao[MENU_S][XIS]              = A07;

    prox_estado_MTransicao[EXCLUIR][BOLINHA]  = MENU_S;
    acao_MTransicao[EXCLUIR][BOLINHA]         = A04;

    prox_estado_MTransicao[EXCLUIR][XIS]      = MENU_S;
    acao_MTransicao[EXCLUIR][XIS]             = E03;
}

int obter_Acao(int estado, int evento)
{
    return acao_MTransicao[estado][evento];
}

int obter_Estado(int estado, int evento)
{
    return prox_estado_MTransicao[estado][evento];
}

// ====================================================================
// filaEventos — única função responsável por avançar a máquina
// ====================================================================
void filaEventos(void *p)
{
    for (;;)
    {        
            // ---- Processamento do controle ----
        if (PS4.isConnected())
        {
            // Cada botão verifica borda de subida e delega à máquina de estados
            if (checa_botao(TRIANGULO)) 
            { 
                Serial.println("Triangulo pressionado"); 
                int novaAcao = obter_Acao(estadoAtual, TRIANGULO);

                if (novaAcao != NENHUMA_ACAO)
                {
                    acaoAtual = novaAcao;
                    executar_Acao();
                    estadoAnterior = estadoAtual;
                    estadoAtual    = obter_Estado(estadoAtual, TRIANGULO);
                } 
            }

            if (checa_botao(BOLINHA))   
            { 
                Serial.println("O pressionado");         
                int novaAcao = obter_Acao(estadoAtual, BOLINHA);

                if (novaAcao != NENHUMA_ACAO)
                {
                    acaoAtual = novaAcao;
                     executar_Acao();
                    estadoAnterior = estadoAtual;
                    estadoAtual    = obter_Estado(estadoAtual, BOLINHA);
                }   
            }

            if (checa_botao(XIS))       
            { 
                Serial.println("X pressionado");         
                int novaAcao = obter_Acao(estadoAtual, XIS);

                if (novaAcao != NENHUMA_ACAO)
                {
                    acaoAtual = novaAcao;
                    executar_Acao();
                    estadoAnterior = estadoAtual;
                    estadoAtual    = obter_Estado(estadoAtual, XIS);
                }  
            }

            if (checa_botao(QUADRADO))  
            { 
                Serial.println("Quadrado pressionado");  
                int novaAcao = obter_Acao(estadoAtual, QUADRADO);

                if (novaAcao != NENHUMA_ACAO)
                {
                    acaoAtual = novaAcao;
                    executar_Acao();
                    estadoAnterior = estadoAtual;
                    estadoAtual    = obter_Estado(estadoAtual, QUADRADO);
                } 
            }
        }
        if (estadoAtual == MANUAL || estadoAtual == ADICAO || estadoAtual == EDICAO){
          executar_Acao();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void executar_Acao()
{
  
      switch(acaoAtual){
        case A01: 
          Serial.println("Voltou ao menu principal"); 
          break;

        case A02: 
          Serial.println("Entrou no modo manual");    
          xSemaphoreGive(move);
          break;

        case A03: 
          ponto_atual = 0;
          Serial.println("Entrou no modo automatico");
          break;

        case A04: 
          Serial.println("Entrou no menu de pontos"); 
          break;

        case A05: 
          Serial.println("Modo adicao");    
          xSemaphoreGive(move);          
          break;

        case A06: 
          Serial.println("Modo edicao");    
          xSemaphoreGive(move);          
          break;

        case A07: 
          Serial.println("Modo exclusao");            
          break;

        case E01: 
          Serial.println("Ponto adicionado");
          adicionarPonto();
          break;

        case E02: 
          Serial.println("Ponto editado");  
          editarPonto();          
          break;

        case E03: 
          Serial.println("Ponto excluido");    
          excluirPonto();       
          break;

        case M01: 
          Serial.println("Movendo para a posicao");    
          modoAutomatico();       
          break;


        default:  break;
      
    }
}


// ====================================================================
// Leitura de botão com detecção de borda de subida
// ====================================================================
int checa_botao(int evento)
{
    bool atu = false;
    bool *ant = nullptr;

    switch (evento)
    {
        case TRIANGULO: atu = PS4.Triangle(); ant = &triangulo_ant; break;
        case QUADRADO:  atu = PS4.Square();   ant = &quadrado_ant;  break;
        case XIS:       atu = PS4.Cross();    ant = &xis_ant;       break;
        case BOLINHA:   atu = PS4.Circle();   ant = &bolinha_ant;   break;
        case L1:        atu = PS4.L1();       ant = &l1_ant;        break;
        case R1:        atu = PS4.R1();       ant = &r1_ant;        break;
        case UP:        atu = PS4.Up();       ant = &up_ant;        break;
        case DOWN:      atu = PS4.Down();     ant = &down_ant;      break;
        default:        return 0;
    }

    bool pressionado = (atu == true && *ant == false);
    *ant = atu;
    return pressionado ? 1 : 0;
}

// ====================================================================
// MODO AUTOMÁTICO
// ====================================================================
void modoAutomatico() {

    // Aplica o ponto atual nos servos e eletroímã
    aplicaAngulo(pontos[ponto_atual][1]);
    Serial.println("ang");
    aplicaAltura(pontos[ponto_atual][0]);
    Serial.println("alt");
    ima = pontos[ponto_atual][2];
    Serial.println("im");
    digitalWrite(IMA_PIN, ima);
}

void aplicaAngulo(int angulo_req)
{
    if (angulo < angulo_req)
    {
        while (angulo < angulo_req)
        {
            angulo += 4;
            servo1.write(angulo);
        }
    }
    if (angulo > angulo_req)
    {
        while (angulo > angulo_req)
        {
            angulo -= 4;
            servo1.write(angulo);
        }
    }
}

void aplicaAltura(int altura_req)
{
    while (altura_atual < altura_req)
    {
      altura_atual++;
      servo2.write(129);
      delay(1000);
      servo2.write(95);
    }
    while (altura_atual > altura_req)
    {
      altura_atual--;
      servo2.write(65);
      delay(1010);
      servo2.write(95);
    }
}

// ====================================================================
// PONTOS
// ====================================================================


void movimentacao(void *p)
{
  for (;;)
  {
    xSemaphoreTake(move, portMAX_DELAY);
    if (estadoAtual == MANUAL){
            if (abs(PS4.LStickY()) >= 20) {
        if (PS4.LStickY() > 0)
          vel = (int)(0.3f * PS4.LStickY() + 89.4f);
        else
          vel = (int)(0.3f * PS4.LStickY() + 100.6f);
        servo2.write(vel);
      } else {
        vel = 95;
        servo2.write(95);
      }
    }else{
    if (checa_botao(UP))
    {
      if (altura < 2){
        altura++;
        aplicaAltura(altura);
      }
    }
    if (checa_botao(DOWN))
    {
      if (altura > 0)
      {
        altura--;
        aplicaAltura(altura);
      }
    }
    }
    if (PS4.L1() > 0 && angulo < 180)
    {
      angulo += 5;
      servo1.write(angulo);
    }
    if (PS4.R1() > 0 && angulo > 0)
    {
      angulo -= 5;
      servo1.write(angulo);
    }

      // Eletroímã — QUADRADO com detecção de borda
      bool estadoAtualQuadrado = PS4.Square();
      if (estadoAtualQuadrado && !ultimoEstadoQuadrado)
      {
          if (ima == 0){
            ima = 1; 
          }else{
            ima = 0;
          }
          digitalWrite(IMA_PIN, ima);
      }
      ultimoEstadoQuadrado = estadoAtualQuadrado;
      delay(100);
  }
}
void modoExcluir()
{

}

void adicionarPonto() {
    if (maior_ponto >= NUM_PONTOS - 1){
      Serial.printf("NUMERO DE PONTOS MUITO GRANDE");
    }else{
    pontos[++maior_ponto][0] = altura;
    pontos[maior_ponto][1] = angulo;
    pontos[maior_ponto][2] = ima;
    Serial.printf("Ponto P%d adicionado\n", maior_ponto);
    }
}

// EDICAO — sobrescreve o ponto atual com a posição atual
void editarPonto() {
  
    pontos[ponto_atual][0] = altura;
    pontos[ponto_atual][1] = angulo;
    pontos[ponto_atual][2] = ima;
    Serial.printf("Ponto P%d editado\n", ponto_atual + 1);
}

// EXCLUIR — remove o ponto atual e ajusta o índice
void excluirPonto() {
    if (pontos[0][0] == -1) return;
        while (ponto_atual < maior_ponto){
          pontos[ponto_atual][0] = pontos[ponto_atual+1][0];
          pontos[ponto_atual][1] = pontos[ponto_atual+1][1];
          pontos[ponto_atual][2] = pontos[ponto_atual+1][2];
          ponto_atual += 1;
        }
        pontos[ponto_atual][0] = -1;
        pontos[ponto_atual][1] = -1;
        pontos[ponto_atual][2] = -1;
        ponto_atual = 0;
        maior_ponto -= 1;
    Serial.printf("Ponto excluido. Total: %d\n", maior_ponto);
}

// ====================================================================
// SETUP
// ====================================================================
void setup()
{
    Serial.begin(115200);
    delay(1000);
    Serial.println("\nIniciado MAGGRUS");

    // Pinos
    Serial.println("Configurando pinos...");
    pinMode(LED_BUILTIN, OUTPUT);
    pinMode(SERVO1_PIN,  OUTPUT);
    pinMode(SERVO2_PIN,  OUTPUT);
    pinMode(IMA_PIN,     OUTPUT);
    digitalWrite(IMA_PIN, ima);
    Serial.println("Pinos ok");

    // Servos
    servo1.setPeriodHertz(50);
    servo1.attach(SERVO1_PIN, 500, 2400);
    servo1.write(angulo);
    Serial.println("Servo1 ok");

    servo2.setPeriodHertz(50);
    servo2.attach(SERVO2_PIN, 500, 2400);
    servo2.write(vel);
    Serial.println("Servo2 ok");

    // Display
    Serial.println("Iniciando display...");
    Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
    if (!display.begin(I2C_ADDRESS, true)) { for (;;); }
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(0, 0);
    display.println("MAGGRUS");
    display.println("Iniciando...");
    display.display();
    Serial.println("Display ok");

    // Máquina de estados
    init_maquina();

    move = xSemaphoreCreateBinary();

    xTaskCreatePinnedToCore(filaEventos, "FE", 4096, NULL, 1, NULL, 1);

    xTaskCreatePinnedToCore(updateDisplay, "Display", 4096, NULL, 1, NULL, 1);

    xTaskCreatePinnedToCore(movimentacao, "Movimentando", 4096, NULL, 2, NULL, 1);


    // PS4
    PS4.begin("CC:DB:A7:91:5E:CE");
    Serial.println("Setup ok");
    delay(3000);
}
// ====================================================================
// LOOP
// ====================================================================
void loop() {
  if (PS4.isConnected() && !ps4Connected) {
    ps4Connected = true;
    Serial.println("Controle conectado!");
  }
  if (!PS4.isConnected() && ps4Connected) {
    ps4Connected = false;
    Serial.println("Controle desconectado!");
  }
  vTaskDelay(pdMS_TO_TICKS(500));
}