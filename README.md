# Escalonador Rate Monotonic + Servidor Aperiódico

Sistema de tempo real no ESP32 com FreeRTOS demonstrando Rate Monotonic (RM), análise de escalonabilidade e servidor de tarefas aperiódicas.

---

## 🎯 Objetivos

1. **3 Tarefas Periódicas** com períodos distintos (1Hz, 1.5Hz, 2Hz)
2. **Prioridades Automáticas** via Rate Monotonic (menor período = maior prioridade)
3. **Tarefa Aperiódica** acionada por botão físico (GPIO 0 - BOOT)
4. **Análise de Escalonabilidade** (U vs Ub - Liu & Layland)
5. **Métricas em Tempo Real** (jitter, deadline misses, tempos de resposta)
6. **Visualização** via GPIO e Teleplot

---

## 📊 Estrutura das Tarefas

| Tarefa    | Período        | Exec. | Prioridade RM | GPIO |
| --------- | -------------- | ----- | ------------- | ---- |
| Task_1    | 1000ms (1 Hz)  | 300ms | 2 (menor)     | 12   |
| Task_2    | 667ms (1.5 Hz) | 200ms | 3             | 27   |
| Task_3    | 500ms (2 Hz)   | 150ms | 4 (maior)     | 25   |
| Aperiodic | Evento         | 100ms | 2             | 32   |

**GPIO 13**: Indicador de deadline miss  
**GPIO 0**: Botão BOOT (aciona tarefa aperiódica)

---

## 📐 Análise de Escalonabilidade

### Cálculo de Utilização

```
U = C₁/T₁ + C₂/T₂ + C₃/T₃
U = 300/1000 + 200/667 + 150/500
U = 0.300 + 0.300 + 0.300 = 0.900
```

### Limite de Liu & Layland

```
Ub = n(2^(1/n) - 1)
Ub = 3(2^(1/3) - 1) ≈ 0.7798
```

### Conclusão Teórica

**U (0.90) > Ub (0.78)** → Sistema **POSSIVELMENTE escalonável** ⚠️

O teste de Liu & Layland é **suficiente mas não necessário**. Quando U > Ub, é necessário análise de tempo de resposta para confirmar escalonabilidade.

**Análise de Tempo de Resposta:**

- Task_3: R₃ = 150ms ≤ T₃ = 500ms ✓
- Task_2: R₂ = 350ms ≤ T₂ = 667ms ✓
- Task_1: R₁ = 800ms ≤ T₁ = 1000ms ✓

**Sistema CONFIRMADO como ESCALONÁVEL** através da análise de tempo de resposta ✅

**Nota sobre os Valores de Execução**:

- Os valores no código (300000, 200000, 150000 µs) representam o tempo de **busy-wait** para simular carga de processamento.
- Durante esse tempo, a **CPU está realmente ocupada** (não é apenas delay).
- Para fins de análise de escalonabilidade, esses são os valores corretos de **C** (tempo de execução).
- A utilização **U = 0.90** reflete a carga real sobre o sistema.
- O sistema é escalonável porque a análise de tempo de resposta confirma que **Rᵢ ≤ Tᵢ** para todas as tarefas.

---

## 🚀 Como Executar

### 1. Compilar e Carregar

```bash
pio run -t upload
```

### 2. Visualizar no Teleplot

```
Ctrl + Shift + P → "Teleplot: Open"
```

Você verá:

- Gráficos Task_1, Task_2, Task_3 (0/1)
- Gráfico Aperiodic (0/1)
- Métricas atualizadas a cada 10s
- Análise de escalonabilidade no console

### 3. Acionar Tarefa Aperiódica

Pressione o **botão BOOT** do ESP32 (GPIO 0).

---

## 📊 Métricas Coletadas

### Tarefas Periódicas

- **Activation Count**: Número de ativações
- **Deadline Misses**: Deadlines perdidos (deve ser 0)
- **Avg Execution Time**: Tempo médio real de execução
- **Max Response Time**: Maior tempo de resposta
- **Max Jitter**: Variação máxima entre ativações

### Tarefa Aperiódica

- **Activation Count**: Vezes acionada
- **Avg/Max/Min Response Time**: Latência desde o evento

---

## 📈 Visualização

### Teleplot (Recomendado)

- Gráficos em tempo real de todas as tarefas
- Métricas numéricas a cada 10s
- Console com análise de escalonabilidade

### LEDs Físicos

Conecte LEDs nos GPIOs:

- **GPIO 12**: Task_1 (pisca 1x/s)
- **GPIO 27**: Task_2 (pisca 1.5x/s)
- **GPIO 25**: Task_3 (pisca 2x/s)
- **GPIO 32**: Aperiódica (acende ao pressionar botão)
- **GPIO 13**: Deadline miss (pisca se houver erro)

---

## 🔬 Experimentos

### 1. Sistema em Regime Normal

- Execute por 30-60s
- Verifique: deadline misses = 0
- Observe periodicidade constante

### 2. Impacto da Tarefa Aperiódica

- Pressione botão várias vezes
- Compare jitter e tempos de resposta antes/depois
- Verifique se há deadline misses

### 3. Análise de Preempção

- No Teleplot, veja Task_3 interrompendo Task_1 e Task_2
- Task_3 tem maior prioridade (menor período)

---

## 📁 Arquivos do Projeto

- **`src/main.cpp`**: Código principal
- **`METRICAS_TELEPLOT.md`**: Guia de métricas e validação
- **`GUIA_TELEPLOT.md`**: Como usar o Teleplot
- **`TEORIA.md`**: Fundamentação teórica de RM
- **`analyze_logs.py`**: Script para análise de logs (opcional)

---

## 📚 Conceitos Implementados

✅ **Rate Monotonic Scheduling**  
✅ **Análise de Escalonabilidade (Liu & Layland)**  
✅ **Medição de Jitter**  
✅ **Detecção de Deadline Miss**  
✅ **Servidor de Tarefas Aperiódicas**  
✅ **Medição Precisa de Tempos** (`esp_timer_get_time()`)  
✅ **Visualização em Tempo Real** (Teleplot)  
✅ **Prioridades Fixas Preemptivas**

---

## 🛠️ Requisitos

- **Hardware**: ESP32 DevKit
- **Software**: PlatformIO, VS Code, Extensão Teleplot
- **Opcional**: LEDs + resistores 220Ω para visualização física

---

## 📖 Referências

- **Liu & Layland (1973)**: "Scheduling Algorithms for Multiprogramming in a Hard-Real-Time Environment"
- **FreeRTOS Documentation**: https://www.freertos.org/
- **ESP32 Technical Reference**: Espressif Systems

---
