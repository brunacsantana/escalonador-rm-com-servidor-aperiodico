# 📊 Guia de Métricas no Teleplot

## 🎯 O que você verá no Teleplot

Todas as análises e métricas são exibidas automaticamente:

- **Gráficos de execução** (0/1) das tarefas
- **Métricas de desempenho** atualizadas a cada 10 segundos
- **Análise de escalonabilidade** (U e Ub)
- **Logs textuais** de eventos

---

## 📈 Gráficos Disponíveis

### 1. Execução das Tarefas

```
>Task_1:0/1     → Tarefa 1 (1 Hz - 1000ms) - GPIO 12
>Task_2:0/1     → Tarefa 2 (1.5 Hz - 667ms) - GPIO 27
>Task_3:0/1     → Tarefa 3 (2 Hz - 500ms) - GPIO 25
>Aperiodic:0/1  → Tarefa aperiódica (botão BOOT GPIO 0) - GPIO 32
```

- **1** = Executando (LED aceso)
- **0** = Inativa (LED apagado)

### 2. Análise de Escalonabilidade

```
>Utilization_Total     → U = 0.650
>Utilization_Limit     → Ub = 0.7798
```

**Interpretação:**

- **U ≤ Ub**: ESCALONÁVEL ✅
- **Ub < U ≤ 1**: POSSIVELMENTE escalonável ⚠️
- **U > 1**: NÃO escalonável ❌

### 3. Métricas por Tarefa (a cada 10s)

```
>Task_X_Activations        → Número de ativações
>Task_X_DeadlineMisses     → Deadlines perdidos (deve ser 0)
>Task_X_AvgExecTime_us     → Tempo médio de execução
>Task_X_MaxResponse_us     → Pior tempo de resposta
>Task_X_MaxJitter_us       → Máximo jitter observado
```

### 4. Tarefa Aperiódica

```
>Aperiodic_Activations     → Número de vezes acionada
>Aperiodic_AvgResponse_us  → Tempo médio de resposta
>Aperiodic_MaxResponse_us  → Pior caso
>Aperiodic_MinResponse_us  → Melhor caso
```

### 5. Indicador de Erro

```
>DeadlineMiss_Indicator    → Pulso quando ocorre deadline miss
```

---

## 🎨 Como Usar

### 1. Abrir Teleplot

```
Ctrl + Shift + P → "Teleplot: Open"
```

### 2. Organizar Painéis

**Painel 1 - Execução:**

- Task_1, Task_2, Task_3, Aperiodic, DeadlineMiss_Indicator

**Painel 2 - Utilização:**

- Utilization_Total, Utilization_Limit

**Painel 3 - Tempos:**

- Task_1/2/3_MaxResponse_us

**Painel 4 - Qualidade:**

- Task_1/2/3_DeadlineMisses, Task_1/2/3_MaxJitter_us

---

## ✅ Validação dos Requisitos

### 1. Tarefas Periódicas

- **Task_1**: 1 Hz (1000ms) - GPIO 12
- **Task_2**: 1.5 Hz (667ms) - GPIO 27
- **Task_3**: 2 Hz (500ms) - GPIO 25

### 2. Prioridades RM

```
Task_3 (500ms)  → Prioridade 4 (maior - menor período)
Task_2 (667ms)  → Prioridade 3
Task_1 (1000ms) → Prioridade 2 (menor - maior período)
```

### 3. Tarefa Aperiódica

Pressione **botão BOOT** (GPIO 0) e veja gráfico `Aperiodic` ativar.

### 4. GPIOs

- 12, 27, 25 → Tarefas periódicas
- 32 → Tarefa aperiódica
- 13 → Deadline miss
- 0 → Botão BOOT

### 5. Análise Teórica

```
U = 0.300 + 0.300 + 0.300 = 0.900
Ub = 3(2^(1/3) - 1) ≈ 0.7798
U > Ub → Requer análise de tempo de resposta
Resultado: ESCALONÁVEL (confirmado por R ≤ T)
```

### 6. Métricas Reais

Medidas com `esp_timer_get_time()`:

- Tempo de execução
- Tempo de resposta
- Jitter
- Deadline misses

---
