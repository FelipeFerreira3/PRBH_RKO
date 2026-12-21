#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <stdexcept>
#include <algorithm>
#include <iomanip>
#include <unordered_map>
#include <cmath>

// ============================================================
// CONFIGURACAO DO LEAVE-ONE-OUT (mude apenas aqui)
// 1 = exclui Alg 1 (LS)
// 2 = exclui Alg 2 (RI)
// 3 = exclui Alg 3 (ENAR-1p)
// 4 = exclui Alg 4 (MinMax)
// ============================================================
constexpr int HEURISTICA_EXCLUIDA = 1;
constexpr int NUM_RUNS_PADRAO = 10;

struct Stats {
    std::vector<int> alg; // alg[0] = Alg 1, alg[1] = Alg 2, alg[2] = Alg 3, alg[3] = Alg 4
    int ociosas = 0;
    int moves = 0;     // OFV final (inclui penalidade se inviavel)
    int realMoves = 0; // Realocacoes efetivamente executadas
};

class PRB {
public:
    int numStacks = 0;
    int numRemove = 0;
    int numBlocks = 0;
    int numMaxHeight = 40;
    std::vector<std::vector<int>> stackMatrix;
    std::vector<int> stackSize;
    std::vector<int> stackHeight;

    int numMaxWidthDiff = 0;
    int numStackMaxHeight = 0;
    int numMaxTemp = 0;

    std::vector<int> blockWidth;
    std::vector<int> blockHeight;
    std::vector<int> blockTemp;
    std::vector<int> blockWeight;

    std::vector<int> minWidthInStack;
    int solNumber = 0;
    int guess = 0;

    int select_from_top5(const int bestStack[5], int first_empty_stack,
                         double stackDecider, const std::vector<double>& dest_prob) const {
        for (int k = 0; k < 5; k++) {
            if (stackDecider < dest_prob[k] && bestStack[4 - k] != -1) {
                return bestStack[4 - k];
            }
        }
        if (stackDecider < dest_prob[5] && first_empty_stack != -1) {
            return first_empty_stack;
        }
        if (bestStack[0] != -1) {
            return bestStack[0];
        }
        return first_empty_stack;
    }

    int calc_minmax_tiebreak(int stackIdx, int nextBlockStack,
                             const std::vector<std::vector<int>>& currentMatrix,
                             const std::vector<int>& currentSize) const {
        int min_block = -1;
        for (int j = 0; j < currentSize[stackIdx]; j++) {
            if (min_block == -1 || currentMatrix[stackIdx][j] < min_block) {
                min_block = currentMatrix[stackIdx][j];
            }
        }

        int b = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
        if (b > numRemove) b = numRemove + 1;
        if (min_block > numRemove) min_block = numRemove + 1;

        if (min_block == -1)
            return numRemove + 1;
        if (b > min_block)
            return (numRemove * 2) - min_block + 2;
        return min_block - b;
    }

    int get_lowest_stack(int nextBlockStack,
                         const std::vector<std::vector<int>>& currentMatrix,
                         const std::vector<int>& currentSize,
                         const std::vector<int>& currentHeight,
                         const std::vector<int>& currentMinWidth,
                         double stackDecider,
                         const std::vector<double>& dest_prob) const {
        int bestStack[5] = {-1, -1, -1, -1, -1};
        int bestScore[5] = {-1, -1, -1, -1, -1};
        int first_empty_stack = -1;

        for (int i = 0; i < numStacks; i++) {
            if (!valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)) {
                continue;
            }
            if (currentSize[i] == 0) {
                if (first_empty_stack != -1) {
                    continue;
                }
                first_empty_stack = i;
            }

            int current_score = calc_minmax_tiebreak(i, nextBlockStack, currentMatrix, currentSize);
            for (int k = 0; k < 5; k++) {
                bool better = (bestStack[k] == -1) ||
                              (currentSize[i] < currentSize[bestStack[k]]) ||
                              (currentSize[i] == currentSize[bestStack[k]] && current_score < bestScore[k]);
                if (better) {
                    for (int m = 4; m > k; m--) {
                        bestStack[m] = bestStack[m - 1];
                        bestScore[m] = bestScore[m - 1];
                    }
                    bestStack[k] = i;
                    bestScore[k] = current_score;
                    break;
                }
            }
        }

        return select_from_top5(bestStack, first_empty_stack, stackDecider, dest_prob);
    }

    int get_min_blocking_stack(int nextBlockStack,
                               const std::vector<std::vector<int>>& currentMatrix,
                               const std::vector<int>& currentSize,
                               const std::vector<int>& currentHeight,
                               const std::vector<int>& currentMinWidth,
                               double stackDecider,
                               const std::vector<double>& dest_prob) const {
        int bestStack[5] = {-1, -1, -1, -1, -1};
        int bestBlocking[5] = {-1, -1, -1, -1, -1};
        int bestScore[5] = {numRemove * 2, numRemove * 2, numRemove * 2, numRemove * 2, numRemove * 2};
        int first_empty_stack = -1;

        int movedBlock = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];

        for (int i = 0; i < numStacks; i++) {
            if (!valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)) {
                continue;
            }
            if (currentSize[i] == 0) {
                if (first_empty_stack != -1) {
                    continue;
                }
                first_empty_stack = i;
            }

            int current_score = calc_minmax_tiebreak(i, nextBlockStack, currentMatrix, currentSize);
            int blocking = 0;
            for (int j = 0; j < currentSize[i]; j++) {
                if (movedBlock > currentMatrix[i][j] && currentMatrix[i][j] <= numRemove) {
                    blocking++;
                }
            }

            for (int k = 0; k < 5; k++) {
                bool better = (bestStack[k] == -1) ||
                              (blocking < bestBlocking[k]) ||
                              (blocking == bestBlocking[k] && current_score < bestScore[k]);
                if (better) {
                    for (int m = 4; m > k; m--) {
                        bestStack[m] = bestStack[m - 1];
                        bestBlocking[m] = bestBlocking[m - 1];
                        bestScore[m] = bestScore[m - 1];
                    }
                    bestStack[k] = i;
                    bestBlocking[k] = blocking;
                    bestScore[k] = current_score;
                    break;
                }
            }
        }

        return select_from_top5(bestStack, first_empty_stack, stackDecider, dest_prob);
    }

    int get_ENAR(int nextBlockStack,
                 const std::vector<std::vector<int>>& currentMatrix,
                 const std::vector<int>& currentSize,
                 const std::vector<int>& currentHeight,
                 const std::vector<int>& currentMinWidth,
                 int nextBlock,
                 double stackDecider,
                 const std::vector<double>& dest_prob) const {
        int bestStack[5] = {-1, -1, -1, -1, -1};
        double bestScore[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
        int first_empty_stack = -1;

        int moved_block = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];

        for (int i = 0; i < numStacks; i++) {
            if (!valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)) {
                continue;
            }
            if (currentSize[i] == 0) {
                if (first_empty_stack != -1) {
                    continue;
                }
                first_empty_stack = i;
            }

            int min_block = -1;
            for (int j = 0; j < currentSize[i]; j++) {
                if (min_block == -1 || currentMatrix[i][j] < min_block) {
                    min_block = currentMatrix[i][j];
                }
            }

            int total = numBlocks - currentSize[i] - nextBlock + 1;
            bool has_retrievable = (currentSize[i] > 0 && min_block <= numRemove);

            int blocking = 0;
            double block_rate_1 = 0.0;
            if (has_retrievable) {
                blocking = total - (min_block - nextBlock);
                block_rate_1 = (total > 0) ? double(blocking) / double(total) : 0.0;
            }

            double current_score = 0.0;
            double block_rate_2 = 0.0;
            if (has_retrievable && moved_block > min_block) {
                current_score = 1.0;
                blocking--;
                block_rate_2 = (total - 1 > 0) ? double(blocking) / double(total - 1) : 0.0;
            } else {
                current_score = 0.0;
                if (moved_block <= numRemove) {
                    blocking = (total - 1) - (moved_block - nextBlock);
                    block_rate_2 = (total - 1 > 0) ? double(blocking) / double(total - 1) : 0.0;
                } else {
                    block_rate_2 = 0.0;
                }
            }

            current_score += block_rate_2 - block_rate_1;

            for (int k = 0; k < 5; k++) {
                if (bestStack[k] == -1 || current_score < bestScore[k]) {
                    for (int m = 4; m > k; m--) {
                        bestStack[m] = bestStack[m - 1];
                        bestScore[m] = bestScore[m - 1];
                    }
                    bestStack[k] = i;
                    bestScore[k] = current_score;
                    break;
                }
            }
        }

        return select_from_top5(bestStack, first_empty_stack, stackDecider, dest_prob);
    }

    int get_min_max_stack(int nextBlockStack,
                          const std::vector<std::vector<int>>& currentMatrix,
                          const std::vector<int>& currentSize,
                          const std::vector<int>& currentHeight,
                          const std::vector<int>& currentMinWidth,
                          double stackDecider,
                          const std::vector<double>& dest_prob) const {
        int bestStack[5] = {-1, -1, -1, -1, -1};
        int bestScore[5] = {-1, -1, -1, -1, -1};
        int first_empty_stack = -1;

        for (int i = 0; i < numStacks; i++) {
            if (!valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)) {
                continue;
            }
            if (currentSize[i] == 0) {
                if (first_empty_stack != -1) {
                    continue;
                }
                first_empty_stack = i;
            }

            int current_score = calc_minmax_tiebreak(i, nextBlockStack, currentMatrix, currentSize);
            for (int k = 0; k < 5; k++) {
                if (bestStack[k] == -1 || current_score < bestScore[k]) {
                    for (int m = 4; m > k; m--) {
                        bestStack[m] = bestStack[m - 1];
                        bestScore[m] = bestScore[m - 1];
                    }
                    bestStack[k] = i;
                    bestScore[k] = current_score;
                    break;
                }
            }
        }

        return select_from_top5(bestStack, first_empty_stack, stackDecider, dest_prob);
    }

    void load(const std::string& name) {
        std::ifstream file(name);
        if (!file.is_open()) throw std::runtime_error("File not found: " + name);

        std::string line;
        std::getline(file, line);
        std::stringstream ss(line);
        ss >> numStacks >> numRemove >> numBlocks;

        numMaxHeight = std::max(40, numBlocks);

        std::cout << "[PRB] Loaded: " << numStacks << " stacks, "
                  << numRemove << " removable blocks, " << numBlocks << " total blocks.\n";

        stackMatrix.assign(numStacks, std::vector<int>(numMaxHeight, 0));
        stackSize.assign(numStacks, 0);

        for (int i = 0; i < numStacks; i++) {
            file >> stackSize[i];
            if (stackSize[i] > numMaxHeight) {
                throw std::runtime_error("Pilha " + std::to_string(i) + " excede numMaxHeight.");
            }
            for (int j = 0; j < stackSize[i]; j++) {
                file >> stackMatrix[i][j];
            }
        }

        file >> numMaxWidthDiff;
        file >> numStackMaxHeight;
        file >> numMaxTemp;

        blockWidth.assign(numBlocks, 0);
        blockHeight.assign(numBlocks, 0);
        blockTemp.assign(numBlocks, 0);
        blockWeight.assign(numBlocks, 0);

        for (int i = 0; i < numBlocks; i++) {
            file >> blockWidth[i];
            file >> blockHeight[i];
            file >> blockTemp[i];
            file >> blockWeight[i];
        }

        stackHeight.assign(numStacks, 0);
        minWidthInStack.assign(numStacks, 0);
        for (int i = 0; i < numStacks; i++) {
            int total_height = 0;
            int min_width = 0;
            for (int j = 0; j < stackSize[i]; j++) {
                int bIdx = stackMatrix[i][j] - 1;
                total_height += blockHeight[bIdx];
                if (min_width == 0 || blockWidth[bIdx] < min_width) {
                    min_width = blockWidth[bIdx];
                }
            }
            stackHeight[i] = total_height;
            minWidthInStack[i] = min_width;
        }
    }

    int next_stack(const std::vector<std::vector<int>>& currentMatrix,
                   const std::vector<int>& currentSize,
                   int nextBlock) const {
        for (int i = 0; i < numStacks; i++) {
            for (int j = 0; j < currentSize[i]; j++) {
                if (currentMatrix[i][j] == nextBlock) {
                    return i;
                }
            }
        }
        return -1;
    }

    int valid_destination(int i, int nextBlockStack,
                          const std::vector<std::vector<int>>& currentMatrix,
                          const std::vector<int>& currentSize,
                          const std::vector<int>& currentHeight,
                          const std::vector<int>& currentMinWidth) const {
        if (i == nextBlockStack) return 0;
        if (currentSize[nextBlockStack] <= 0) return 0;
        if (currentSize[i] >= numMaxHeight) return 0;

        int movedBlock = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
        int bIdx = movedBlock - 1;

        if (blockHeight[bIdx] + currentHeight[i] > numStackMaxHeight) {
            return 0;
        }

        if (currentSize[i] > 0) {
            if (blockWidth[bIdx] > currentMinWidth[i] + numMaxWidthDiff) {
                return 0;
            }
            bool movedHot = (blockTemp[bIdx] > numMaxTemp);
            bool destHot = (blockTemp[currentMatrix[i][0] - 1] > numMaxTemp);
            if (movedHot != destHot) {
                return 0;
            }
        }

        return 1;
    }

    int remove_block(int stackIdx,
                     std::vector<std::vector<int>>& currentMatrix,
                     std::vector<int>& currentSize,
                     std::vector<int>& currentHeight,
                     std::vector<int>& currentMinWidth) const {
        int removed_block = currentMatrix[stackIdx][currentSize[stackIdx] - 1];

        currentMatrix[stackIdx][currentSize[stackIdx] - 1] = 0;
        currentSize[stackIdx]--;
        currentHeight[stackIdx] -= blockHeight[removed_block - 1];

        if (currentSize[stackIdx] == 0) {
            currentMinWidth[stackIdx] = 0;
        } else if (currentMinWidth[stackIdx] == blockWidth[removed_block - 1]) {
            int min_width = 0;
            for (int j = 0; j < currentSize[stackIdx]; j++) {
                int aux = blockWidth[currentMatrix[stackIdx][j] - 1];
                if (min_width == 0 || aux < min_width) {
                    min_width = aux;
                }
            }
            currentMinWidth[stackIdx] = min_width;
        }
        return removed_block;
    }

    void move_block(int destination, int block,
                    std::vector<std::vector<int>>& currentMatrix,
                    std::vector<int>& currentSize,
                    std::vector<int>& currentMinWidth,
                    std::vector<int>& currentHeight) const {
        currentMatrix[destination][currentSize[destination]] = block;
        currentSize[destination]++;
        currentHeight[destination] += blockHeight[block - 1];
        if (currentSize[destination] == 1 || blockWidth[block - 1] < currentMinWidth[destination]) {
            currentMinWidth[destination] = blockWidth[block - 1];
        }
    }

    void remove_target(int& nextBlock, int& nextBlockStack,
                       std::vector<int>& currentSize,
                       std::vector<std::vector<int>>& currentMatrix,
                       std::vector<int>& currentHeight,
                       std::vector<int>& currentMinWidth) const {
        remove_block(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth);
        nextBlock++;
        if (nextBlock <= numRemove) {
            nextBlockStack = next_stack(currentMatrix, currentSize, nextBlock);
        } else {
            nextBlockStack = -1;
        }
    }

    void realocate_block(int& moves, int destination, int nextBlockStack,
                         std::vector<int>& currentSize,
                         std::vector<std::vector<int>>& currentMatrix,
                         std::vector<int>& currentHeight,
                         std::vector<int>& currentMinWidth) const {
        int removed_block = remove_block(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth);
        moves++;
        move_block(destination, removed_block, currentMatrix, currentSize, currentMinWidth, currentHeight);
    }

    bool verify(const std::vector<double>& sol, Stats& stats, int excludedAlg, bool verbose = true) {
        if (excludedAlg < 1 || excludedAlg > 4) {
            std::cerr << "[ERRO] HEURISTICA_EXCLUIDA invalida (" << excludedAlg << "). Use 1, 2, 3 ou 4.\n";
            return false;
        }

        // Monta a lista das 3 heuristicas ativas em ordem crescente
        std::vector<int> activeAlgs;
        for (int h = 1; h <= 4; h++) {
            if (h != excludedAlg) activeAlgs.push_back(h);
        }

        stats.alg.assign(4, 0);
        stats.ociosas = 0;
        stats.moves = 0;
        stats.realMoves = 0;

        // Leave-one-out: 2*guess + 3 + (3*6) = 2*guess + 21
        constexpr size_t EXTRA_KEYS = 3 + 3 * 6;
        if (sol.size() < EXTRA_KEYS || (sol.size() - EXTRA_KEYS) % 2 != 0) {
            std::cerr << "[ERRO] Tamanho invalido do vetor sol (" << sol.size()
                      << ") para leave-one-out (esperado 2*guess + 21).\n";
            return false;
        }
        guess = static_cast<int>((sol.size() - EXTRA_KEYS) / 2);

        int nextBlock = 1;
        int moves = 0;
        int destination = -1;
        int dex_index = 0;
        int removed = 0;
        std::vector<int> count_alg(4, 0);

        std::vector<double> alg_prob(3, 0.0);
        std::vector<std::vector<double>> dest_probs(3, std::vector<double>(6, 0.0));

        std::vector<std::vector<int>> currentMatrix = stackMatrix;
        std::vector<int> currentSize = stackSize;
        std::vector<int> currentHeight = stackHeight;
        std::vector<int> currentMinWidth = minWidthInStack;

        auto printYard = [&](const std::string& titulo) {
            if (!verbose) return;
            std::cout << "  [" << titulo << "]\n";
            for (int s = 0; s < numStacks; s++) {
                std::cout << "    Pilha " << s << " (h=" << currentHeight[s]
                          << "/" << numStackMaxHeight << ", minW=" << currentMinWidth[s] << "): ";
                if (currentSize[s] == 0) {
                    std::cout << "(vazia)";
                } else {
                    for (int h = 0; h < currentSize[s]; h++) {
                        std::cout << currentMatrix[s][h] << " ";
                    }
                }
                std::cout << "\n";
            }
        };

        auto checkMoveConstraints = [&](int src, int dest, int step) -> bool {
            if (dest < 0 || dest >= numStacks) {
                std::cerr << "[ERRO Passo " << step << "] Pilha destino invalida: " << dest << "\n";
                return false;
            }
            if (dest == src) {
                std::cerr << "[ERRO Passo " << step << "] Movimento para a mesma pilha: " << src << "\n";
                return false;
            }
            if (src < 0 || src >= numStacks || currentSize[src] <= 0) {
                std::cerr << "[ERRO Passo " << step << "] Tentativa de mover de pilha invalida/vazia: " << src << "\n";
                return false;
            }
            if (currentSize[dest] >= numMaxHeight) {
                std::cerr << "[ERRO Passo " << step << "] Pilha " << dest << " excede numMaxHeight (" << numMaxHeight << ")\n";
                return false;
            }

            int block = currentMatrix[src][currentSize[src] - 1];
            int bIdx = block - 1;

            int calcDestHeight = 0;
            for (int h = 0; h < currentSize[dest]; h++) {
                calcDestHeight += blockHeight[currentMatrix[dest][h] - 1];
            }
            if (calcDestHeight + blockHeight[bIdx] > numStackMaxHeight) {
                std::cerr << "[ERRO Passo " << step << "] Bloco " << block << " na pilha " << dest
                          << " excede numStackMaxHeight (" << calcDestHeight + blockHeight[bIdx]
                          << " > " << numStackMaxHeight << ")\n";
                return false;
            }

            bool movedHot = (blockTemp[bIdx] > numMaxTemp);
            for (int h = 0; h < currentSize[dest]; h++) {
                int belowBlock = currentMatrix[dest][h];
                int belowIdx = belowBlock - 1;

                if (blockWidth[bIdx] > blockWidth[belowIdx] + numMaxWidthDiff) {
                    std::cerr << "[ERRO Passo " << step << "] Bloco " << block << " (largura " << blockWidth[bIdx]
                              << ") viola numMaxWidthDiff (" << numMaxWidthDiff
                              << ") sobre bloco " << belowBlock << " (largura " << blockWidth[belowIdx]
                              << ") na pilha " << dest << "\n";
                    return false;
                }

                bool belowHot = (blockTemp[belowIdx] > numMaxTemp);
                if (movedHot != belowHot) {
                    std::cerr << "[ERRO Passo " << step << "] Bloco " << block << " (temp " << blockTemp[bIdx]
                              << ") viola compatibilidade termica (limite " << numMaxTemp
                              << ") com bloco " << belowBlock << " (temp " << blockTemp[belowIdx]
                              << ") na pilha " << dest << "\n";
                    return false;
                }
            }
            return true;
        };

        auto checkIntegrity = [&](int nextBlk, const std::string& momento) -> bool {
            std::vector<int> count(numBlocks + 1, 0);

            for (int s = 0; s < numStacks; s++) {
                int calcHeight = 0;
                int calcMinWidth = 0;

                if (currentSize[s] < 0 || currentSize[s] > numMaxHeight) {
                    std::cerr << "[ERRO Integridade " << momento << "] currentSize invalido na pilha "
                              << s << ": " << currentSize[s] << "\n";
                    return false;
                }

                for (int h = 0; h < currentSize[s]; h++) {
                    int b = currentMatrix[s][h];
                    if (b < 1 || b > numBlocks) {
                        std::cerr << "[ERRO Integridade " << momento << "] Bloco invalido (" << b
                                  << ") na pilha " << s << " pos " << h << "\n";
                        return false;
                    }
                    count[b]++;
                    calcHeight += blockHeight[b - 1];
                    if (calcMinWidth == 0 || blockWidth[b - 1] < calcMinWidth) {
                        calcMinWidth = blockWidth[b - 1];
                    }
                }

                for (int h = currentSize[s]; h < numMaxHeight; h++) {
                    if (currentMatrix[s][h] != 0) {
                        std::cerr << "[ERRO Integridade " << momento << "] Lixo acima do topo na pilha "
                                  << s << " pos " << h << " (valor " << currentMatrix[s][h] << ")\n";
                        return false;
                    }
                }

                if (calcHeight != currentHeight[s]) {
                    std::cerr << "[ERRO Integridade " << momento << "] currentHeight dessincronizado na pilha "
                              << s << " (esperado " << calcHeight << ", atual " << currentHeight[s] << ")\n";
                    return false;
                }
                if (calcMinWidth != currentMinWidth[s]) {
                    std::cerr << "[ERRO Integridade " << momento << "] currentMinWidth dessincronizado na pilha "
                              << s << " (esperado " << calcMinWidth << ", atual " << currentMinWidth[s] << ")\n";
                    return false;
                }
            }

            for (int b = 1; b < nextBlk; b++) {
                if (count[b] != 0) {
                    std::cerr << "[ERRO Integridade " << momento << "] Bloco " << b
                              << " ja deveria ter sido removido, mas ainda aparece " << count[b] << "x.\n";
                    return false;
                }
            }
            for (int b = nextBlk; b <= numBlocks; b++) {
                if (count[b] != 1) {
                    std::cerr << "[ERRO Integridade " << momento << "] Bloco " << b
                              << " aparece " << count[b] << "x (esperado 1).\n";
                    return false;
                }
            }
            return true;
        };

        auto build_cum_prob = [&](int offset, int len, std::vector<double>& prob) {
            double total = 0.0;
            for (int i = 0; i < len; i++) {
                total += sol[offset + i];
            }
            if (total > 0.0) {
                double acc = 0.0;
                for (int i = 0; i < len; i++) {
                    acc += sol[offset + i] / total;
                    prob[i] = acc;
                }
                prob[len - 1] = 1.0;
            }
        };

        build_cum_prob(2 * guess,      3, alg_prob);
        build_cum_prob(2 * guess + 3,  6, dest_probs[0]);
        build_cum_prob(2 * guess + 9,  6, dest_probs[1]);
        build_cum_prob(2 * guess + 15, 6, dest_probs[2]);

        int nextBlockStack = next_stack(currentMatrix, currentSize, nextBlock);

        if (verbose) {
            std::cout << "\n--- Iniciando Verificacao (Sem Alg " << excludedAlg << ") ---\n";
            std::cout << "Heuristicas ativas: Alg " << activeAlgs[0]
                      << ", Alg " << activeAlgs[1]
                      << ", Alg " << activeAlgs[2] << "\n";
            std::cout << "Stacks: " << numStacks
                      << " | Blocos: " << numBlocks
                      << " | Remover: " << numRemove
                      << " | Guess: " << guess
                      << " | Tamanho de Sol: " << sol.size() << "\n";
            std::cout << "Alg prob acumulada: [" << alg_prob[0] << ", "
                      << alg_prob[1] << ", " << alg_prob[2] << "]\n";
        }

        if (!checkIntegrity(nextBlock, "Inicial")) {
            return false;
        }
        printYard("Patio Inicial");

        bool stoppedByDeadEnd = false;

        for (int m = 0; m <= guess && nextBlock <= numRemove; m++) {
            while (nextBlock <= numRemove) {
                if (nextBlockStack < 0 || nextBlockStack >= numStacks || currentSize[nextBlockStack] <= 0) {
                    std::cerr << "[ERRO] nextBlock (" << nextBlock << ") nao localizado em pilha valida.\n";
                    return false;
                }
                int top_block = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
                if (top_block == nextBlock) {
                    int pilhaOrigem = nextBlockStack;
                    remove_target(nextBlock, nextBlockStack, currentSize, currentMatrix, currentHeight, currentMinWidth);
                    removed++;
                    if (verbose) {
                        std::cout << "  -> [RETIRADA] Bobina alvo " << top_block
                                  << " retirada da pilha " << pilhaOrigem
                                  << " (proximo alvo: " << (nextBlock <= numRemove ? std::to_string(nextBlock) : "NENHUM") << ")\n";
                    }
                } else {
                    break;
                }
            }

            if (nextBlock <= numRemove && m < guess) {
                double key = sol[m];
                double stackKey = sol[guess + dex_index];

                int slot = 2;
                if (key < alg_prob[0])      slot = 0;
                else if (key < alg_prob[1]) slot = 1;
                else                        slot = 2;

                int alg = activeAlgs[slot];
                const std::vector<double>& activeDestProb = dest_probs[slot];

                int blockingBlock = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];

                switch (alg) {
                    case 1:
                        destination = get_lowest_stack(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth, stackKey, activeDestProb);
                        break;
                    case 2:
                        destination = get_min_blocking_stack(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth, stackKey, activeDestProb);
                        break;
                    case 3:
                        destination = get_ENAR(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth, nextBlock, stackKey, activeDestProb);
                        break;
                    case 4:
                        destination = get_min_max_stack(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth, stackKey, activeDestProb);
                        break;
                }
                dex_index++;

                if (verbose) {
                    std::cout << "  [Iter m=" << m << "] Alvo=" << nextBlock
                              << " (pilha " << nextBlockStack << "), topo bloqueante=" << blockingBlock
                              << " | key_alg=" << key << " -> Alg " << alg
                              << " | key_pilha=" << stackKey << " -> destino=" << destination << "\n";
                }

                if (destination == -1) {
                    if (verbose) {
                        std::cout << "  [PARADA] Nenhuma pilha destino valida (destination == -1) para mover bobina "
                                  << blockingBlock << " da pilha " << nextBlockStack << ".\n";
                    }
                    stoppedByDeadEnd = true;
                    break;
                }

                if (!checkMoveConstraints(nextBlockStack, destination, moves + 1)) {
                    return false;
                }

                int srcStack = nextBlockStack;
                count_alg[alg - 1]++;
                realocate_block(moves, destination, nextBlockStack, currentSize, currentMatrix, currentHeight, currentMinWidth);

                if (verbose) {
                    std::cout << "  -> [MOVIMENTO #" << moves << "] Bobina " << blockingBlock
                              << ": Pilha " << srcStack << " -> Pilha " << destination << "\n";
                }
                printYard("Apos Movimento #" + std::to_string(moves));

                if (!checkIntegrity(nextBlock, "Passo " + std::to_string(moves))) {
                    return false;
                }
            }
        }

        if (verbose && !stoppedByDeadEnd && nextBlock <= numRemove) {
            std::cout << "  [PARADA] Limite de realocacoes atingido (guess=" << guess
                      << ") com bobinas pendentes a partir de " << nextBlock << ".\n";
        }

        if (!checkIntegrity(nextBlock, "Final")) {
            return false;
        }

        bool valida = (nextBlock > numRemove) && (removed == numRemove);
        int realMoves = moves;
        if (!valida) {
            moves += 2 * guess + (numRemove - nextBlock + 1);
        }

        std::cout << "Moves (OFV calculado): " << moves
                  << " | Realocacoes efetivas: " << realMoves << "\n";
        std::cout << "Blocos removidos: " << removed << "/" << numRemove << "\n";
        std::cout << "Chaves ociosas: " << (guess - realMoves) << "\n";
        std::cout << "Alg 1:" << count_alg[0]
                  << " Alg 2:" << count_alg[1]
                  << " Alg 3:" << count_alg[2]
                  << " Alg 4:" << count_alg[3] << "\n";

        stats.alg = count_alg;
        stats.realMoves = realMoves;
        stats.ociosas = guess - realMoves;
        stats.moves = moves;
        return valida;
    }
};

struct InstanceAgg {
    long long alg[4] = {0, 0, 0, 0};
    long long sumOciosas = 0;
    double sumBestTime = 0.0;
    int validRuns = 0;
    int totalRunsSeen = 0;
    std::vector<double> runValues;   // OFV de cada execucao (ordem 1..N)
    std::vector<int> invalidRunIds;  // Indices 1-based das execucoes invalidas
};

struct RunRecord {
    std::string instancePath;
    std::vector<double> sol;
    double ofvFile = -1.0;
    double bestTime = 0.0;
    bool hasInstance = false;
    bool hasSol = false;
};

static std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

static std::string extractInstanceName(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    return (pos == std::string::npos) ? path : path.substr(pos + 1);
}

static std::string formatOfv(double val) {
    if (val < 0.0) return "";
    double rounded = std::round(val);
    if (std::abs(val - rounded) < 1e-6) {
        return std::to_string(static_cast<long long>(rounded));
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << val;
    return oss.str();
}

int main(int argc, char* argv[]) {
    int excludedAlg        = (argc > 4) ? std::stoi(argv[4]) : HEURISTICA_EXCLUIDA;
    std::string inputFile  = (argc > 1) ? argv[1] : "saida.txt";
    std::string outputFile = (argc > 2) ? argv[2] : ("tabela_sem_h" + std::to_string(excludedAlg) + ".csv");
    int numRuns            = (argc > 3) ? std::stoi(argv[3]) : NUM_RUNS_PADRAO;

    if (excludedAlg < 1 || excludedAlg > 4) {
        std::cerr << "Erro: HEURISTICA_EXCLUIDA deve ser 1, 2, 3 ou 4.\n";
        return 1;
    }

    std::ifstream in(inputFile);
    if (!in.is_open()) {
        std::cerr << "Erro ao abrir arquivo de entrada: " << inputFile << "\n";
        return 1;
    }

    std::vector<std::string> instanceOrder;
    std::unordered_map<std::string, InstanceAgg> aggMap;

    PRB problem;
    std::string lastLoadedPath;
    bool loadedOk = false;

    int totalRuns = 0;
    int totalValid = 0;
    int totalInvalid = 0;
    int totalOfvMismatch = 0;

    auto processRecord = [&](const RunRecord& rec) {
        if (!rec.hasInstance || !rec.hasSol) return;
        totalRuns++;

        std::string instName = extractInstanceName(rec.instancePath);
        if (aggMap.find(instName) == aggMap.end()) {
            instanceOrder.push_back(instName);
        }
        InstanceAgg& agg = aggMap[instName];
        agg.totalRunsSeen++;
        int runIdx = agg.totalRunsSeen; // 1-based (1..numRuns)

        if (runIdx > numRuns) {
            std::cerr << "[AVISO] " << instName << " tem mais execucoes (" << runIdx
                      << ") que numRuns (" << numRuns << ").\n";
        }

        if (rec.instancePath != lastLoadedPath) {
            try {
                problem.load(rec.instancePath);
                lastLoadedPath = rec.instancePath;
                loadedOk = true;
            } catch (const std::exception& e) {
                std::cerr << "[ERRO LOAD] " << rec.instancePath << ": " << e.what() << "\n";
                loadedOk = false;
            }
        }

        if (!loadedOk) {
            agg.runValues.push_back(rec.ofvFile);
            agg.invalidRunIds.push_back(runIdx);
            totalInvalid++;
            return;
        }

        Stats stats;
        bool valida = problem.verify(rec.sol, stats, excludedAlg, false);

        if (!valida) {
            double valRegistro = (rec.ofvFile >= 0.0) ? rec.ofvFile : static_cast<double>(stats.moves);
            agg.runValues.push_back(valRegistro);
            agg.invalidRunIds.push_back(runIdx);
            totalInvalid++;
            std::cerr << "[INVALIDA] " << instName
                      << " | Run #" << runIdx
                      << " | OFV arquivo: " << rec.ofvFile
                      << " | verify moves: " << stats.moves
                      << " | ociosas: " << stats.ociosas << "\n";
            return;
        }

        agg.runValues.push_back(static_cast<double>(stats.moves));

        if (stats.ociosas < 0) {
            std::cerr << "[AVISO OCIOSAS < 0] " << instName
                      << " | Run #" << runIdx
                      << " | ociosas: " << stats.ociosas
                      << " | sol.size: " << rec.sol.size()
                      << " | realMoves: " << stats.realMoves << "\n";
        }

        if (rec.ofvFile >= 0.0 && std::abs(rec.ofvFile - static_cast<double>(stats.moves)) > 1e-6) {
            totalOfvMismatch++;
            std::cerr << "[DIVERGENCIA OFV] " << instName
                      << " | Run #" << runIdx
                      << " | OFV arquivo: " << rec.ofvFile
                      << " | verify moves: " << stats.moves << "\n";
        }

        for (int k = 0; k < 4 && k < static_cast<int>(stats.alg.size()); k++) {
            agg.alg[k] += stats.alg[k];
        }
        agg.sumOciosas  += stats.ociosas;
        agg.sumBestTime += rec.bestTime;
        agg.validRuns++;
        totalValid++;
    };

    RunRecord current;
    std::string line;

    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty()) continue;

        if (line.rfind("Instance:", 0) == 0) {
            if (current.hasInstance) {
                processRecord(current);
                current = RunRecord{};
            }
            current.instancePath = trim(line.substr(9));
            current.hasInstance = true;
        } else if (line.rfind("Sol:", 0) == 0) {
            current.sol.clear();
            std::stringstream ss(line.substr(4));
            for (double val; ss >> val; ) current.sol.push_back(val);
            current.hasSol = true;
        } else if (line.rfind("OFV:", 0) == 0) {
            try {
                current.ofvFile = std::stod(trim(line.substr(4)));
            } catch (...) {}
        } else if (line.rfind("Best time:", 0) == 0) {
            std::string valStr = trim(line.substr(10));
            if (!valStr.empty() && valStr.back() == 's') valStr.pop_back();
            try {
                current.bestTime = std::stod(valStr);
            } catch (...) {}
        }
    }
    if (current.hasInstance) {
        processRecord(current);
    }

    std::ofstream out(outputFile);
    if (!out.is_open()) {
        std::cerr << "Erro ao criar arquivo de saida: " << outputFile << "\n";
        return 1;
    }

    // Cabecalho do CSV
    out << "instancia,alg1,alg2,alg3,alg4,chaves_ociosas,media_best_time";
    for (int r = 1; r <= numRuns; r++) {
        out << ",exec" << r;
    }
    out << ",invalidas\n";

    // Linhas do CSV
    for (const std::string& instName : instanceOrder) {
        const InstanceAgg& agg = aggMap[instName];
        double mediaBestTime = (agg.validRuns > 0) ? (agg.sumBestTime / agg.validRuns) : 0.0;

        out << instName << ","
            << agg.alg[0] << ","
            << agg.alg[1] << ","
            << agg.alg[2] << ","
            << agg.alg[3] << ","
            << agg.sumOciosas << ","
            << std::fixed << std::setprecision(3) << mediaBestTime;

        for (int r = 0; r < numRuns; r++) {
            out << ",";
            if (r < static_cast<int>(agg.runValues.size())) {
                out << formatOfv(agg.runValues[r]);
            }
        }

        out << ",";
        for (size_t idx = 0; idx < agg.invalidRunIds.size(); idx++) {
            if (idx > 0) out << "-";
            out << agg.invalidRunIds[idx];
        }
        out << "\n";
    }

    std::cout << "\n=== Resumo da Verificacao (Sem Alg " << excludedAlg << ") ===\n"
              << "Instancias processadas: " << instanceOrder.size() << "\n"
              << "Execucoes totais:       " << totalRuns << "\n"
              << "Validas:                " << totalValid << "\n"
              << "Invalidas:              " << totalInvalid << "\n"
              << "Divergencias de OFV:    " << totalOfvMismatch << "\n"
              << "Colunas de execucao:    " << numRuns << "\n"
              << "Arquivo gerado:         " << outputFile << "\n";

    return (totalInvalid == 0 && totalOfvMismatch == 0) ? 0 : 1;
}