// Sistema de Escalonamento Rate Monotonic (RM) com Servidor de Tarefas Aperiódicas
// Implementa 3 tarefas periódicas com prioridades automáticas e 1 tarefa aperiódica
// Inclui métricas de desempenho, visualização via Teleplot e análise de escalonabilidade

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

// Seleção de core para ESP32
#if CONFIG_FREERTOS_UNICORE
static const BaseType_t app_cpu = 0;
#else
static const BaseType_t app_cpu = 1;
#endif

// Pinos de visualização (GPIOs para LEDs indicadores)
const int TASK1_PIN = 12;
const int TASK2_PIN = 27;
const int TASK3_PIN = 25;
const int APERIODIC_PIN = 32;
const int DEADLINE_MISS_PIN = 13;

const int APERIODIC_BUTTON_PIN = 0; // Botão onboard BOOT

struct TaskInfo
{
  const char *name;
  uint32_t period_ms;
  uint32_t execution_time_us;
  uint32_t gpio_pin;
  UBaseType_t priority;
  TaskHandle_t handle;

  // Métricas coletadas em tempo real
  uint32_t activation_count;
  uint32_t deadline_misses;
  uint64_t total_exec_time_us;
  uint64_t max_response_time_us;
  uint64_t last_activation_time;
  int64_t max_jitter_us;
};

// T1: 1000ms (1 Hz)   - Menor prioridade
// T2: 667ms (1.5 Hz)  - Prioridade média
// T3: 500ms (2 Hz)    - Maior prioridade
TaskInfo periodic_tasks[3] = {
    {"Task_1", 1000, 300000, TASK1_PIN, 0, NULL, 0, 0, 0, 0, 0, 0},
    {"Task_2", 667, 200000, TASK2_PIN, 0, NULL, 0, 0, 0, 0, 0, 0},
    {"Task_3", 500, 150000, TASK3_PIN, 0, NULL, 0, 0, 0, 0, 0, 0}};

const int NUM_PERIODIC_TASKS = 3;

// Métricas da tarefa aperiódica
struct
{
  uint32_t activation_count;
  uint64_t total_response_time_us;
  uint64_t max_response_time_us;
  uint64_t min_response_time_us;
} aperiodic_metrics = {0, 0, 0, UINT64_MAX};

SemaphoreHandle_t aperiodic_sem;
SemaphoreHandle_t mutex;

volatile bool system_started = false;

// Simula carga de CPU com busy-wait preciso
void simulate_cpu_load(uint32_t duration_us)
{
  uint64_t start = esp_timer_get_time();
  while ((esp_timer_get_time() - start) < duration_us)
  {
    __asm__ __volatile__("nop");
  }
}

void assign_rm_priorities()
{
  // Bubble sort simples (apenas 3 tarefas)
  for (int i = 0; i < NUM_PERIODIC_TASKS - 1; i++)
  {
    for (int j = 0; j < NUM_PERIODIC_TASKS - i - 1; j++)
    {
      if (periodic_tasks[j].period_ms > periodic_tasks[j + 1].period_ms)
      {
        TaskInfo temp = periodic_tasks[j];
        periodic_tasks[j] = periodic_tasks[j + 1];
        periodic_tasks[j + 1] = temp;
      }
    }
  }

  // Atribui prioridades: menor período = maior prioridade
  // Prioridades FreeRTOS: 1 (baixa) a configMAX_PRIORITIES-1 (alta)
  for (int i = 0; i < NUM_PERIODIC_TASKS; i++)
  {
    periodic_tasks[i].priority = (NUM_PERIODIC_TASKS - i) + 1;
  }
}

// Calcula e envia análise de escalonabilidade para Teleplot
void print_schedulability_analysis()
{
  xSemaphoreTake(mutex, portMAX_DELAY);

  float total_utilization = 0.0;

  for (int i = 0; i < NUM_PERIODIC_TASKS; i++)
  {
    float utilization = (float)periodic_tasks[i].execution_time_us /
                        (periodic_tasks[i].period_ms * 1000.0);
    total_utilization += utilization;
  }

  // Limite de Liu & Layland para RM: U_b = n(2^(1/n) - 1)
  float ub = NUM_PERIODIC_TASKS * (pow(2.0, 1.0 / NUM_PERIODIC_TASKS) - 1.0);

  Serial.printf(">Utilization_Total:%.4f\n", total_utilization);
  Serial.printf(">Utilization_Limit:%.4f\n", ub);

  xSemaphoreGive(mutex);
}

// Envia métricas coletadas para Teleplot
void print_runtime_metrics()
{
  xSemaphoreTake(mutex, portMAX_DELAY);

  for (int i = 0; i < NUM_PERIODIC_TASKS; i++)
  {
    if (periodic_tasks[i].activation_count > 0)
    {
      uint64_t avg_exec = periodic_tasks[i].total_exec_time_us /
                          periodic_tasks[i].activation_count;

      // Envia métricas periódicas para Teleplot
      Serial.printf(">%s_Activations:%lu\n", periodic_tasks[i].name, periodic_tasks[i].activation_count);
      Serial.printf(">%s_DeadlineMisses:%lu\n", periodic_tasks[i].name, periodic_tasks[i].deadline_misses);
      Serial.printf(">%s_AvgExecTime_us:%llu\n", periodic_tasks[i].name, avg_exec);
      Serial.printf(">%s_MaxResponse_us:%llu\n", periodic_tasks[i].name, periodic_tasks[i].max_response_time_us);
      Serial.printf(">%s_MaxJitter_us:%lld\n", periodic_tasks[i].name, periodic_tasks[i].max_jitter_us);
    }
  }

  if (aperiodic_metrics.activation_count > 0)
  {
    uint64_t avg_resp = aperiodic_metrics.total_response_time_us /
                        aperiodic_metrics.activation_count;

    // Envia métricas aperiódicas para Teleplot
    Serial.printf(">Aperiodic_Activations:%lu\n", aperiodic_metrics.activation_count);
    Serial.printf(">Aperiodic_AvgResponse_us:%llu\n", avg_resp);
    Serial.printf(">Aperiodic_MaxResponse_us:%llu\n", aperiodic_metrics.max_response_time_us);
    Serial.printf(">Aperiodic_MinResponse_us:%llu\n", aperiodic_metrics.min_response_time_us);
  }

  xSemaphoreGive(mutex);
}

void IRAM_ATTR aperiodic_button_isr()
{
  BaseType_t xHigherPriorityTaskWoken = pdFALSE;

  // Libera semáforo para ativar tarefa aperiódica
  xSemaphoreGiveFromISR(aperiodic_sem, &xHigherPriorityTaskWoken);

  // Força troca de contexto se necessário
  if (xHigherPriorityTaskWoken)
  {
    portYIELD_FROM_ISR();
  }
}

void periodic_task(void *parameters)
{
  TaskInfo *task_info = (TaskInfo *)parameters;
  TickType_t last_wake_time = xTaskGetTickCount();
  const TickType_t period_ticks = pdMS_TO_TICKS(task_info->period_ms);

  uint64_t expected_activation_time = esp_timer_get_time();

  while (1)
  {
    // Marca início da execução
    uint64_t start_time = esp_timer_get_time();

    // Calcula jitter (diferença entre ativação real e esperada)
    int64_t jitter = (int64_t)(start_time - expected_activation_time);
    if (abs(jitter) > abs(task_info->max_jitter_us))
    {
      task_info->max_jitter_us = jitter;
    }

    expected_activation_time += (task_info->period_ms * 1000);

    // Sinaliza início da execução via GPIO
    digitalWrite(task_info->gpio_pin, HIGH);

    // Envia estado inicial (LED aceso) para Teleplot
    xSemaphoreTake(mutex, portMAX_DELAY);
    Serial.printf(">%s:1\n", task_info->name);
    xSemaphoreGive(mutex);

    // Durante a execução, o LED permanece aceso e o gráfico mostra "1"
    simulate_cpu_load(task_info->execution_time_us);

    // Sinaliza fim da execução via GPIO
    digitalWrite(task_info->gpio_pin, LOW);

    // Envia estado final (LED apagado) para Teleplot
    xSemaphoreTake(mutex, portMAX_DELAY);
    Serial.printf(">%s:0\n", task_info->name);
    xSemaphoreGive(mutex);

    // Marca fim e calcula métricas
    uint64_t end_time = esp_timer_get_time();
    uint64_t response_time = end_time - start_time;

    // Atualiza métricas
    task_info->activation_count++;
    task_info->total_exec_time_us += response_time;
    if (response_time > task_info->max_response_time_us)
    {
      task_info->max_response_time_us = response_time;
    }

    // Verifica e deadline miss
    if (response_time > (task_info->period_ms * 1000))
    {
      task_info->deadline_misses++;

      // Sinaliza deadline miss
      digitalWrite(DEADLINE_MISS_PIN, HIGH);

      xSemaphoreTake(mutex, portMAX_DELAY);
      Serial.printf(">DeadlineMiss_Indicator:1\n");
      xSemaphoreGive(mutex);

      vTaskDelay(pdMS_TO_TICKS(10));
      digitalWrite(DEADLINE_MISS_PIN, LOW);

      xSemaphoreTake(mutex, portMAX_DELAY);
      Serial.printf(">DeadlineMiss_Indicator:0\n");
      xSemaphoreGive(mutex);
    }

    task_info->last_activation_time = end_time;

    // Aguarda próximo período (garante periodicidade exata)
    vTaskDelayUntil(&last_wake_time, period_ticks);
  }
}

void aperiodic_task(void *parameters)
{
  while (1)
  {
    // Aguarda semáforo liberado pela ISR
    if (xSemaphoreTake(aperiodic_sem, portMAX_DELAY) == pdTRUE)
    {
      uint64_t start_time = esp_timer_get_time();

      // Sinaliza execução via GPIO
      digitalWrite(APERIODIC_PIN, HIGH);

      // Sinaliza início no Teleplot
      xSemaphoreTake(mutex, portMAX_DELAY);
      Serial.println(">Aperiodic:1");
      xSemaphoreGive(mutex);

      // Simula processamento de 100ms
      simulate_cpu_load(100000);

      digitalWrite(APERIODIC_PIN, LOW);

      // Sinaliza fim no Teleplot
      xSemaphoreTake(mutex, portMAX_DELAY);
      Serial.println(">Aperiodic:0");
      xSemaphoreGive(mutex);

      // Marca fim e calcula métricas
      uint64_t end_time = esp_timer_get_time();
      uint64_t response_time = end_time - start_time;

      // Atualiza métricas
      aperiodic_metrics.activation_count++;
      aperiodic_metrics.total_response_time_us += response_time;
      if (response_time > aperiodic_metrics.max_response_time_us)
      {
        aperiodic_metrics.max_response_time_us = response_time;
      }
      if (response_time < aperiodic_metrics.min_response_time_us)
      {
        aperiodic_metrics.min_response_time_us = response_time;
      }
    }
  }
}

// Tarefa de monitoramento (imprime métricas periodicamente)
void monitor_task(void *parameters)
{
  const TickType_t monitor_period = pdMS_TO_TICKS(10000);
  TickType_t last_wake_time = xTaskGetTickCount();

  while (1)
  {
    vTaskDelayUntil(&last_wake_time, monitor_period);

    if (system_started)
    {
      print_runtime_metrics();
    }
  }
}

void setup()
{
  // Inicializa Serial
  Serial.begin(115200);
  vTaskDelay(pdMS_TO_TICKS(1000));

  pinMode(TASK1_PIN, OUTPUT);
  pinMode(TASK2_PIN, OUTPUT);
  pinMode(TASK3_PIN, OUTPUT);
  pinMode(APERIODIC_PIN, OUTPUT);
  pinMode(DEADLINE_MISS_PIN, OUTPUT);

  digitalWrite(TASK1_PIN, LOW);
  digitalWrite(TASK2_PIN, LOW);
  digitalWrite(TASK3_PIN, LOW);
  digitalWrite(APERIODIC_PIN, LOW);
  digitalWrite(DEADLINE_MISS_PIN, LOW);

  // Configura botão aperiódico (BOOT) com pull-up
  pinMode(APERIODIC_BUTTON_PIN, INPUT_PULLUP);

  // Cria semáforos e mutex
  aperiodic_sem = xSemaphoreCreateBinary();
  mutex = xSemaphoreCreateMutex();

  assign_rm_priorities();
  print_schedulability_analysis();

  system_started = true;

  // Cria tarefas periódicas
  for (int i = 0; i < NUM_PERIODIC_TASKS; i++)
  {
    xTaskCreatePinnedToCore(
        periodic_task,
        periodic_tasks[i].name,
        2048,
        (void *)&periodic_tasks[i],
        periodic_tasks[i].priority,
        &periodic_tasks[i].handle,
        app_cpu);
  }

  // Cria tarefa aperiódica (prioridade intermediária)
  xTaskCreatePinnedToCore(
      aperiodic_task,
      "Aperiodic",
      2048,
      NULL,
      2, // Prioridade entre Task_1 (3) e Task_2 (2)
      NULL,
      app_cpu);

  // Cria tarefa de monitoramento (baixa prioridade)
  xTaskCreatePinnedToCore(
      monitor_task,
      "Monitor",
      4096,
      NULL,
      1,
      NULL,
      app_cpu);

  // Configura interrupção do botão aperiódico
  attachInterrupt(digitalPinToInterrupt(APERIODIC_BUTTON_PIN),
                  aperiodic_button_isr,
                  FALLING);
}

void loop()
{
  vTaskDelay(pdMS_TO_TICKS(1000));
}