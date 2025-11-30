# 📚 Fundamentação Teórica - Rate Monotonic

## 🎯 Sistema de Tempo Real

Sistema onde a **correção** depende não só da lógica, mas do **tempo** de resposta.

**Classificação:**

- **Hard Real-Time**: Deadline NUNCA pode ser perdido (airbag, voo)
- **Soft Real-Time**: Deadline ocasionalmente tolerável (streaming)
- **Firm Real-Time**: Resultado tardio é inútil mas não causa falha

---

## ⚙️ Rate Monotonic (RM)

### Características

- **Prioridade fixa** baseada no período: Menor período → Maior prioridade
- **Preemptivo**: Tarefa de alta prioridade interrompe a de baixa
- **Ótimo**: Se escalonável com qualquer política fixa, é com RM

### Hipóteses

1. Tarefas periódicas
2. Deadline = Período (Di = Ti)
3. Tarefas independentes
4. Tempo de execução Ci conhecido
5. Overhead de troca de contexto negligenciável
6. Tarefas preemptíveis

---

## 📊 Análise de Escalonabilidade

### Utilização

**Total:**

```
U = Σ(Ci / Ti)
```

### Limite de Liu & Layland

```
Ub = n(2^(1/n) - 1)
```

| n   | Ub    |
| --- | ----- |
| 1   | 1.000 |
| 2   | 0.828 |
| 3   | 0.780 |
| ∞   | 0.693 |

**Interpretação:**

- **U ≤ Ub**: ESCALONÁVEL ✓
- **Ub < U ≤ 1**: POSSIVELMENTE escalonável (teste adicional)
- **U > 1**: NÃO escalonável ✗

---

## 📐 Análise de Tempo de Resposta

Quando **U > Ub**, calcular tempo de resposta:

```
Ri = Ci + Σ(ceiling(Ri / Tj) * Cj)  para j > prioridade de i
```

Resolver iterativamente:

```
Ri^(0) = Ci
Ri^(n+1) = Ci + Σ(ceiling(Ri^(n) / Tj) * Cj)
```

**Escalonável se:** Ri ≤ Ti para toda tarefa i

---

## 🔄 Exemplo do Projeto

### Dados

- Task_1: T=1000ms, C=300ms → U₁=0.30
- Task_2: T=667ms, C=200ms → U₂=0.30
- Task_3: T=500ms, C=150ms → U₃=0.30

### Análise

```
U = 0.30 + 0.30 + 0.30 = 0.90
Ub = 3(2^(1/3) - 1) ≈ 0.78

U > Ub → Teste de tempo de resposta necessário
```

**Obs**: Os valores no código (300000µs, 200000µs, 150000µs) são tempos de busy-wait que **consomem CPU real**. O sistema simula carga de processamento mantendo a CPU ocupada durante esses períodos.

### Tempos de Resposta

**Task_3** (maior prioridade):

```
R3 = 150ms (sem interferência)
R3 ≤ T3 (150 ≤ 500) ✓
```

**Task_2**:

```
R2 = 200 + ceiling(R2/500)*150
R2 = 200 + 1*150 = 350ms
R2 ≤ T2 (350 ≤ 667) ✓
```

**Task_1**:

```
R1 = 300 + ceiling(R1/667)*200 + ceiling(R1/500)*150

Iteração 0: R1⁽⁰⁾ = 300ms
Iteração 1: R1⁽¹⁾ = 300 + ceiling(300/667)*200 + ceiling(300/500)*150
           R1⁽¹⁾ = 300 + 1*200 + 1*150 = 650ms

Iteração 2: R1⁽²⁾ = 300 + ceiling(650/667)*200 + ceiling(650/500)*150
           R1⁽²⁾ = 300 + 1*200 + 2*150 = 800ms

Iteração 3: R1⁽³⁾ = 300 + ceiling(800/667)*200 + ceiling(800/500)*150
           R1⁽³⁾ = 300 + 2*200 + 2*150 = 1000ms

Iteração 4: R1⁽⁴⁾ = 300 + ceiling(1000/667)*200 + ceiling(1000/500)*150
           R1⁽⁴⁾ = 300 + 2*200 + 2*150 = 1000ms (convergiu)

R1 = 1000ms
R1 ≤ T1 (1000 ≤ 1000) ✓
```

**Sistema ESCALONÁVEL** ✓

---

## 🎛️ Servidor Aperiódico

Tarefa aperiódica (evento) não se encaixa no modelo RM puro.

### Abordagens

1. **Background Server**: Executa quando nenhuma periódica pronta (latência alta)
2. **Polling Server**: Votação periódica com budget fixo
3. **Deferrable Server**: Preserva budget não usado
4. **Sporadic Server**: Budget reposto apenas quando usado

### Implementação do Projeto: **Background Server com ISR**

Características da implementação:

- **Abordagem**: Background Server modificado com ISR
- **Prioridade fixa**: 2 (intermediária - entre Task_1 e Task_2/3)
- **Acionamento**: ISR detecta evento (botão) → libera semáforo binário
- **Resposta**: Tarefa bloqueada aguarda semáforo (`xSemaphoreTake`)
- **Execução**: Completa quando ativada (100ms de busy-wait)
- **Vantagens**: Baixa latência (ISR imediata), não consome CPU quando inativa
- **Análise**: Considerar como periódica no pior caso para garantias de escalonabilidade

---

## 📊 Jitter

**Jitter** = Variação no tempo entre ativações

### Causas

- Preempção por tarefas de maior prioridade
- Troca de contexto (3-10µs no ESP32)
- Interrupções (ISRs, Wi-Fi)
- Cache miss
- Imprecisão do timer

### Medição

```cpp
jitter = tempo_real - tempo_esperado
```

### Mitigação

- `vTaskDelayUntil()` em vez de `vTaskDelay()`
- Desabilitar Wi-Fi/BT quando não necessário
- Pinar tarefas críticas em core dedicado

---

## 🔍 Deadline Miss

### Causas

- U > 1 (sistema sobrecarregado)
- Ci subestimado
- ISRs não contabilizadas
- Inversão de prioridade (mutex)
- Seções críticas longas

### Detecção

```cpp
if ((tempo_fim - tempo_início) > período) {
    // Deadline miss!
}
```

---

## 📈 Comparação de Políticas

| Política | Prioridade      | Ótima?  | Overhead |
| -------- | --------------- | ------- | -------- |
| **RM**   | Fixa (período)  | Sim\*   | Baixo    |
| **DM**   | Fixa (deadline) | Sim\*   | Baixo    |
| **EDF**  | Dinâmica        | Sim\*\* | Médio    |

\*Para Di = Ti  
\*Para qualquer conjunto escalonável

### Quando usar RM

- Carga previsível
- Di = Ti
- Hardware limitado
- Análise offline

---

## 🛠️ Implementação FreeRTOS

### Mapeamento

| Conceito RM      | FreeRTOS                              |
| ---------------- | ------------------------------------- |
| Tarefa periódica | `xTaskCreate()` + `vTaskDelayUntil()` |
| Prioridade       | `uxPriority` (1-configMAX)            |
| Período          | `pdMS_TO_TICKS(ms)`                   |
| Preempção        | Automática                            |

### Funções-chave

```cpp
// Criar tarefa
xTaskCreatePinnedToCore(func, name, stack, params,
                        priority, &handle, core);

// Delay periódico
TickType_t last = xTaskGetTickCount();
vTaskDelayUntil(&last, period_ticks);

// Medição precisa
uint64_t time_us = esp_timer_get_time();
```

---

## 📖 Referências

1. **Liu & Layland (1973)**: "Scheduling Algorithms for Multiprogramming in a Hard-Real-Time Environment" - _JACM_
2. **Buttazzo (2011)**: _Hard Real-Time Computing Systems_ - Springer
3. **FreeRTOS**: https://www.freertos.org/

---

**Base teórica para o projeto implementado. Ver README.md para detalhes práticos.**
