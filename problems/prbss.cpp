#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <cmath>
#include "rkolib/core/problem.hpp"

class TemplateProblem : public rkolib::core::IProblem {
private:
  int numStacks;     
  int numRemove;
  int numBlocks;  
  int numMaxHeight;
  std::vector<std::vector<int>> stackMatrix;
  std::vector<int> stackSize;
  std::vector<int> stackHeight;


  int numMaxWidthDiff;
  int numStackMaxHeight;
  int numMaxTemp;

  std::vector<int> blockWidth;
  std::vector<int> blockHeight;
  std::vector<int> blockTemp;
  std::vector<int> blockWeight;

  std::vector<int> minWidthInStack;
  int solNumber;
  int guess;



  
  int next_stack(const std::vector<std::vector<int>>& currentMatrix, int nextBlock) const{
    for(int i = 0; i < numStacks; i++){
        for(int j = 0; j < numMaxHeight && currentMatrix[i][j] != 0; j++){
            //std::cout << nextBlock << std::endl;
                if(currentMatrix[i][j] == nextBlock){
                    //std::cout << "r" << i << " " << j << " " << nextBlock << currentMatrix[i][0] << " " << currentMatrix[i][j-3] << " " << currentMatrix[i][j-2] << " " << currentMatrix[i][j-1] << " " << currentMatrix[i][j] << std::endl;
                    return i;
                }
        }
    }
    return -1;
  }

  int valid_destination(int i, int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const {

    if(i == nextBlockStack)
        return 0;
    if(blockHeight[currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1] - 1] + currentHeight[i] > numStackMaxHeight)
        return 0;
    if(currentSize[i] > 0){
        if(blockWidth[currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1] - 1] > currentMinWidth[i] + numMaxWidthDiff)
            return 0;
        if(blockTemp[currentMatrix[i][0] - 1] <= numMaxTemp && blockTemp[currentMatrix[nextBlockStack][0] - 1] > numMaxTemp)
            return 0;
        if(blockTemp[currentMatrix[i][0] - 1] > numMaxTemp && blockTemp[currentMatrix[nextBlockStack][0] - 1] <= numMaxTemp)
            return 0;
    }
    
    return 1;
  }

  int remove_block(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, std::vector<int>& currentHeight, 
     std::vector<int>& currentMinWidth) const{
    
    int removed_block;
    int min_width;
    int aux;
    removed_block = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];

    //ajusta matrizes e vetores
    currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1] = 0;
    currentSize[nextBlockStack]--;
    currentHeight[nextBlockStack] -= blockHeight[removed_block - 1];
    //ajusta o possivel novo bloco de menor largura
    if(currentMinWidth[nextBlockStack] == blockWidth[removed_block - 1]){
        min_width = 0;
        for(int i = 0; i < currentSize[nextBlockStack]; i++){
            aux = blockWidth[currentMatrix[nextBlockStack][i] - 1];
            if(min_width == 0)
                min_width = aux;
            else if(aux < min_width)
                min_width = aux;
        }
        currentMinWidth[nextBlockStack] = min_width;
    }
    return removed_block;
  }

  void move_block(int destination, int block, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, std::vector<int>& currentMinWidth, 
    std::vector<int>& currentHeight) const{

    currentMatrix[destination][currentSize[destination]] = block;
    currentSize[destination]++;
    currentHeight[destination] += blockHeight[block - 1];
    if(currentMinWidth[destination] > blockWidth[block - 1] || currentSize[destination] == 1)
        currentMinWidth[destination] = blockWidth[block - 1];
  }


  int get_lowest_stack_normal(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const {

    int lowest_stack = -1;
    int first_empty_stack = -1;
    int current_score;
    int min_block;
    int stack_score = numRemove*2;
    int b;
    
    for(int i = 0; i < numStacks; i++){
        
            if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){ 
                if(currentSize[i] == 0 && first_empty_stack == -1)
                    first_empty_stack = i;
                
                min_block = -1;
                for(int j = 0; j < currentSize[i]; j++){
                    if(min_block == -1 || currentMatrix[i][j] < min_block)
                        min_block = currentMatrix[i][j];
                }

                b = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
                if(b > numRemove)
                    b = numRemove + 1;
                if (min_block > numRemove)
                    min_block = numRemove + 1;

                if(min_block == -1)
                    current_score = numRemove + 1;
                else if(b > min_block)
                    current_score = (numRemove * 2) - min_block + 2;
                else
                    current_score = min_block - b;

            
                if(lowest_stack == -1 || currentSize[i] < currentSize[lowest_stack] || (currentSize[i] == currentSize[lowest_stack] && current_score < stack_score)){
                        lowest_stack = i;
                        stack_score = current_score;
                }

            }

    }

    if(lowest_stack != -1)
        return lowest_stack;
    return first_empty_stack;   
  }

  int get_min_blocking_stack_normal(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const {
    
    int blocking;
    int minBlock = -1;
    int minValueStack = -1;
    int first_empty_stack = -1;
    int current_score;
    int min_block;
    int stack_score = numRemove*2;
    int b;
    
    for(int i = 0; i < numStacks; i++){
        if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){
            if(currentSize[i] == 0 && first_empty_stack == -1)
                    first_empty_stack = i;

            min_block = -1;
            for(int j = 0; j < currentSize[i]; j++){
                if(min_block == -1 || currentMatrix[i][j] < min_block)
                    min_block = currentMatrix[i][j];
            }

            b = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
            if(b > numRemove)
                b = numRemove + 1;
            if (min_block > numRemove)
                min_block = numRemove + 1;

            if(min_block == -1)
                current_score = numRemove + 1;
            else if(b > min_block)
                current_score = (numRemove * 2) - min_block + 2;
            else
                current_score = min_block - b;


            blocking = 0;
            for(int j = 0; j < numMaxHeight && currentMatrix[i][j] != 0; j++){
                if(currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1] > currentMatrix[i][j]){
                    if(currentMatrix[i][j] <= numRemove)
                        blocking++;
                }
            }

            if(minBlock == -1 || blocking < minBlock || (blocking == minBlock && current_score < stack_score)){
                minBlock = blocking;
                minValueStack = i;
                stack_score = current_score;
            }
        }
    }

    if(minValueStack != -1)
        return minValueStack;
    return first_empty_stack;
  }

  int get_ENAR_normal(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth, int nextBlock) const {
        

    int min_block = -1;
    int first_empty_stack = -1;
    int stack = -1;
    double min_score = -1;
    double current_score;
    int total;
    int blocking;
    double block_rate_1;
    double block_rate_2;
    int moved_block;
    
    for(int i = 0; i < numStacks; i++){
        
        if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){ 
            current_score = 0;
            min_block = -1;
        
            if(currentSize[i] == 0 && first_empty_stack == -1)
                first_empty_stack = i;
          
            
            current_score = 0.0;
            min_block = -1;

            for (int j = 0; j < currentSize[i]; j++) {
                if (min_block == -1 || currentMatrix[i][j] < min_block)
                    min_block = currentMatrix[i][j];
            }

            moved_block = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
            total = numBlocks - currentSize[i] - nextBlock + 1;

            // A pilha só tem risco prévio se não estiver vazia E tiver algum bloco <= numRemove
            bool has_retrievable = (currentSize[i] > 0 && min_block <= numRemove);

            if (has_retrievable) {
                blocking = total - (min_block - nextBlock);
                block_rate_1 = (total > 0) ? double(blocking) / double(total) : 0.0;
            } else {
                block_rate_1 = 0.0;
            }

            if (has_retrievable && moved_block > min_block) {
                // Gera bloqueio imediato sobre um bloco que ainda será retirado
                current_score = 1.0;
                blocking--;
                block_rate_2 = (total - 1 > 0) ? double(blocking) / double(total - 1) : 0.0;
            } else {
                // Não gera bloqueio imediato (pilha vazia, só permanentes, ou moved_block <= min_block)
                current_score = 0.0;
                if (moved_block <= numRemove) {
                    // moved_block passa a ser o novo mínimo retirável da pilha
                    blocking = (total - 1) - (moved_block - nextBlock);
                    block_rate_2 = (total - 1 > 0) ? double(blocking) / double(total - 1) : 0.0;
                } else {
                    // moved_block também é permanente: a pilha continua sem blocos retiráveis
                    block_rate_2 = 0.0;
                }
            }

            current_score += block_rate_2 - block_rate_1;

        
            if (stack == -1 || current_score < min_score){
                min_score = current_score;
                stack = i;
            }
            
        }
    }
    
    if(stack != -1)
        return stack;
    return first_empty_stack;
  }


  int get_min_max_normal(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const {

    int min_block = -1;
    int first_empty_stack = -1;
    int stack = -1;
    int min_score = -1;
    int current_score;
    int b;
    
    for(int i = 0; i < numStacks; i++){
        
        if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){ 
            min_block = -1;
            for(int j = 0; j < currentSize[i]; j++){
                if(min_block == -1 || currentMatrix[i][j] < min_block)
                    min_block = currentMatrix[i][j];
            }

            b = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
            if(b > numRemove)
                b = numRemove + 1;
            if (min_block > numRemove)
                min_block = numRemove + 1;

            if(min_block == -1)
                current_score = numRemove + 1;
            else if(b > min_block)
                current_score = (numRemove * 2) - min_block + 2;
            else
                current_score = min_block - b;
        
            if(min_score == -1 || (min_score > current_score)){
                min_score = current_score;
                stack = i;
            }   
            
        }
    }

    if(stack != -1)
        return stack;
    return first_empty_stack;
  }


  int get_lowest_stack(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize,
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const {

    int lowest_stack = -1;
    int stack_score = -1;
    int first_empty_stack = -1;
    int current_score;
    int min_block;
    int b;
    
    for(int i = 0; i < numStacks; i++){
        
        if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){  

            if(currentSize[i] != 0 || first_empty_stack == -1){
                
                min_block = -1;
                for(int j = 0; j < currentSize[i]; j++){
                    if(min_block == -1 || currentMatrix[i][j] < min_block)
                        min_block = currentMatrix[i][j];
                }

                b = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
                if(b > numRemove)
                    b = numRemove + 1;
                if (min_block > numRemove)
                    min_block = numRemove + 1;

                if(min_block == -1)
                    current_score = numRemove + 1;
                else if(b > min_block)
                    current_score = (numRemove * 2) - min_block + 2;
                else
                    current_score = min_block - b;
                
                if(lowest_stack == -1 || currentSize[i] < currentSize[lowest_stack] || 
                    (currentSize[i] == currentSize[lowest_stack] && current_score < stack_score)){
                    lowest_stack = i;
                    stack_score = current_score;
                }

                
            }
            if(currentSize[i] == 0 && first_empty_stack == -1)
                    first_empty_stack = i;
        }
    }
    return lowest_stack;    
  }


  int get_min_blocking_stack(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const {
    
    int blocking;
    int minBlock = -1;
    int minValueStack = -1;
    int stack_score = numRemove*2;
    int first_empty_stack = -1;
    int min_block;
    int current_score;
    int b;
    
    for(int i = 0; i < numStacks; i++){
        if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){
            

            if(currentSize[i] != 0 || first_empty_stack == -1){

                min_block = -1;
                for(int j = 0; j < currentSize[i]; j++){
                    if(min_block == -1 || currentMatrix[i][j] < min_block)
                        min_block = currentMatrix[i][j];
                }

                b = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
                if(b > numRemove)
                    b = numRemove + 1;
                if (min_block > numRemove)
                    min_block = numRemove + 1;

                if(min_block == -1)
                    current_score = numRemove + 1;
                else if(b > min_block)
                    current_score = (numRemove * 2) - min_block + 2;
                else
                    current_score = min_block - b;


                blocking = 0;
                for(int j = 0; j < numMaxHeight && currentMatrix[i][j] != 0; j++){
                    if(currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1] > currentMatrix[i][j]){
                        if(currentMatrix[i][j] <= numRemove)
                            blocking++;
                    }
                }


                if(minBlock == -1 || blocking < minBlock || (blocking == minBlock && current_score < stack_score)){
                    minBlock = blocking;
                    minValueStack = i;
                    stack_score = current_score;
                }
            }

            if(currentSize[i] == 0 && first_empty_stack == -1)
                first_empty_stack = i;
        }
    }
    return minValueStack;
  }

  int get_ENAR(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth, int nextBlock) const {

    int min_block = -1;
    int first_empty_stack = -1;
    int stack = -1;
    double min_score = -1;
    double current_score;
    int total;
    int blocking;
    double block_rate_1;
    double block_rate_2;
    int moved_block;
    
    for(int i = 0; i < numStacks; i++){
        
        if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){ 
            current_score = 0;
            min_block = -1;
        
    

            if(currentSize[i] != 0 || first_empty_stack == -1){
                
                current_score = 0.0;
                min_block = -1;

                for (int j = 0; j < currentSize[i]; j++) {
                    if (min_block == -1 || currentMatrix[i][j] < min_block)
                        min_block = currentMatrix[i][j];
                }

                moved_block = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
                total = numBlocks - currentSize[i] - nextBlock + 1;

                // A pilha só tem risco prévio se não estiver vazia E tiver algum bloco <= numRemove
                bool has_retrievable = (currentSize[i] > 0 && min_block <= numRemove);

                if (has_retrievable) {
                    blocking = total - (min_block - nextBlock);
                    block_rate_1 = (total > 0) ? double(blocking) / double(total) : 0.0;
                } else {
                    block_rate_1 = 0.0;
                }

                if (has_retrievable && moved_block > min_block) {
                    // Gera bloqueio imediato sobre um bloco que ainda será retirado
                    current_score = 1.0;
                    blocking--;
                    block_rate_2 = (total - 1 > 0) ? double(blocking) / double(total - 1) : 0.0;
                } else {
                    // Não gera bloqueio imediato (pilha vazia, só permanentes, ou moved_block <= min_block)
                    current_score = 0.0;
                    if (moved_block <= numRemove) {
                        // moved_block passa a ser o novo mínimo retirável da pilha
                        blocking = (total - 1) - (moved_block - nextBlock);
                        block_rate_2 = (total - 1 > 0) ? double(blocking) / double(total - 1) : 0.0;
                    } else {
                        // moved_block também é permanente: a pilha continua sem blocos retiráveis
                        block_rate_2 = 0.0;
                    }
                }

                current_score += block_rate_2 - block_rate_1;

            
                if(stack == -1 || (min_score > current_score)){
                    min_score = current_score;
                    stack = i;
                }
            }

            if(currentSize[i] == 0 && first_empty_stack == -1)
                first_empty_stack = i;
        }
    }
    return stack;
  }

  int get_min_max_stack(int nextBlockStack, std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentSize, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const {

    int min_block = -1;
    int first_empty_stack = -1;
    int stack = -1;
    int min_score = -1;
    int current_score;
    int b;
    
    for(int i = 0; i < numStacks; i++){
        
        if(valid_destination(i, nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth)){ 
            
            
        

            if(currentSize[i] != 0 || first_empty_stack == -1){
                min_block = -1;
                for(int j = 0; j < currentSize[i]; j++){
                    if(min_block == -1 || currentMatrix[i][j] < min_block)
                        min_block = currentMatrix[i][j];
                }

                b = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];
                if(b > numRemove)
                    b = numRemove + 1;
                if (min_block > numRemove)
                    min_block = numRemove + 1;

                if(min_block == -1)
                    current_score = numRemove + 1;
                else if(b > min_block)
                    current_score = (numRemove * 2) - min_block + 2;
                else
                    current_score = min_block - b;
            
                if(min_score == -1 || (min_score > current_score)){
                    min_score = current_score;
                    stack = i;
                }
            }

            if(currentSize[i] == 0 && first_empty_stack == -1)
                first_empty_stack = i;
        }
    }
    return stack;
  }

  void remove_target(int& nextBlock, int& nextBlockStack, std::vector<int>& currentSize,std::vector<std::vector<int>>& currentMatrix, 
    std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const{

    remove_block(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth);
    nextBlock++;
    nextBlockStack = next_stack(currentMatrix, nextBlock);
  }

  void realocate_block(int& moves, int& destination, int& nextBlockStack, std::vector<int>& currentSize,
    std::vector<std::vector<int>>& currentMatrix, std::vector<int>& currentHeight, std::vector<int>& currentMinWidth) const{

    int removed_block;

    removed_block = remove_block(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth);    
    moves++;
    move_block(destination, removed_block, currentMatrix, currentSize, currentMinWidth, currentHeight);  
  }

  int guessRealocation(int heuristica) const{
    int guessNextBlock;
    int guessNextBlockStack = 0;
    int guessMoves = 0;
    int guessDestination;
    int guess_top_block;
    int guessRedo;

    std::vector<std::vector<int>> guessMatrix; 
    std::vector<int> guessSize; 
    std::vector<int> guessHeight; 
    std::vector<int> guessMinWidth;

    guessMatrix = stackMatrix;
    guessSize = stackSize; 
    guessHeight = stackHeight;
    guessMinWidth = minWidthInStack;
    guessNextBlock = 1;
    guessNextBlockStack = next_stack(guessMatrix, guessNextBlock);

    for (int m = 0; guessNextBlock <= numRemove; m++) {
            do{
                guessRedo = 0;
                guess_top_block = guessMatrix[guessNextBlockStack][guessSize[guessNextBlockStack] - 1];
                if(guess_top_block == guessNextBlock){
                    remove_target(guessNextBlock, guessNextBlockStack, guessSize, guessMatrix, guessHeight, guessMinWidth);
                    
                    if(guessNextBlock > numRemove)
                        guessRedo = 0;
                    else
                        guessRedo = 1;
                }
            }while(guessRedo == 1);

            if(guessNextBlock <= numRemove){
                guessDestination = -1;
                switch(heuristica){
                    case 1:
                        guessDestination = get_lowest_stack_normal(guessNextBlockStack, guessMatrix, guessSize, guessHeight, guessMinWidth);  
                        break;
                    case 2:
                        guessDestination = get_min_blocking_stack_normal(guessNextBlockStack, guessMatrix, guessSize, guessHeight, guessMinWidth);
                        break;
                    case 3:
                        guessDestination = get_ENAR_normal(guessNextBlockStack, guessMatrix, guessSize, guessHeight, guessMinWidth, guessNextBlock);
                        break;
                    case 4:
                        guessDestination = get_min_max_normal(guessNextBlockStack, guessMatrix, guessSize, guessHeight, guessMinWidth);
                        break;
                }   
                if(guessDestination == -1){
                    guessMoves = 2*numRemove;
                    guessNextBlock = numRemove +1;
                    return -1;
                }
                else
                    realocate_block(guessMoves, guessDestination, guessNextBlockStack, guessSize, guessMatrix, guessHeight, guessMinWidth);
            }
    }
    return guessMoves;
  }

public:
  TemplateProblem() : numStacks(0), numRemove(0), numBlocks(0), numMaxHeight(10), solNumber(0){}
  ~TemplateProblem() override = default;

  void load(const std::string &name) override {
    std::ifstream file(name);
    if (!file.is_open()) throw std::runtime_error("File not found: " + name);

    std::string line;
    std::getline(file, line);
    std::stringstream ss(line);
    ss >> numStacks >> numRemove >> numBlocks;

    std::cout << "[PRB] Loaded: " << numStacks << " stacks, " 
              << numRemove << " removable blocks, " << numBlocks << " total blocks.\n";

    stackMatrix.assign(numStacks, std::vector<int>(numMaxHeight, 0.0));
    stackSize.assign(numStacks, 0);
    
    for (int i = 0; i < numStacks; i++) {
        file >> stackSize[i];
        
        for (int j = 0; j < numMaxHeight && j < stackSize[i]; j++) {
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
    
    for(int i = 0; i < numBlocks; i++){
        file >> blockWidth[i];
        file >> blockHeight[i];
        file >> blockTemp[i];
        file >> blockWeight[i];
    }
    
    stackHeight.assign(numStacks, 0);
    int total_height;
    for(int i = 0; i < numStacks; i++){
        total_height = 0;
        for(int j = 0; j < numMaxHeight && stackMatrix[i][j] > 0; j++){
            total_height += blockHeight[stackMatrix[i][j] - 1];
        }
        stackHeight[i] = total_height;
    }
    int min_width;
    int aux;
    minWidthInStack.assign(numStacks, 0);
    for(int i = 0; i < numStacks; i++){
        min_width = 0;
        for(int j = 0; j < numStackMaxHeight && stackMatrix[i][j] != 0; j++){
            aux = blockWidth[stackMatrix[i][j] - 1];
            if(min_width == 0)
                min_width = aux;
            else if(aux < min_width)
                min_width = aux;
        }
        minWidthInStack[i] = min_width;
    }

    aux = guessRealocation(1);
    guess = aux;
    std::cout << "Heuristica 1: " << aux << std::endl;
    aux = guessRealocation(2);
    if(aux > guess)
        guess = aux;
    std::cout << "Heuristica 2: " << aux << std::endl;
    aux = guessRealocation(3);
    if(aux > guess)
        guess = aux;
    std::cout << "Heuristica 3: " << aux << std::endl;
    aux = guessRealocation(4);
    if(aux > guess)
        guess = aux;
    std::cout << "Heuristica 4: " << aux << std::endl;
    if(guess == -1)
        guess = numBlocks;
    std::cout << "Final guess: " << guess << std::endl;
    
  }

  // =======================================================
  // MÉTODO DECODE
  // =======================================================
  void decode(rkolib::core::TSol &s) const override {
      
    int nextBlock = 1;
    int nextBlockStack = 0;
    int moves = 0;
    int destination;
    int top_block;
    double key;
    int alg;
    double total_alg_key;
    int redo;
    //int dex_index = 0;
   
    std::vector<double> alg_prob(4);

    
    std::vector<std::vector<int>> currentMatrix = stackMatrix; 
    std::vector<int> currentSize = stackSize; 
    std::vector<int> currentHeight = stackHeight; 
    std::vector<int> currentMinWidth = minWidthInStack;
    
    nextBlockStack = next_stack(currentMatrix, nextBlock);
    
    total_alg_key = 0;
    for(int i = 0; i < 4; i++){
        total_alg_key += s.rk[guess + i];
    }
    for(int i = 0; i < 4; i++){
        for(int j = i; j < 4; j++){
            alg_prob[j] += s.rk[guess + i]/total_alg_key;
        }
    }
 
    
    for (int m = 0; m < guess+1 && nextBlock <= numRemove; m++) {

        key = s.rk[m];
        if(key < alg_prob[0])
            alg = 1;
        else if (key < alg_prob[1])
            alg = 2;        
        else if (key < alg_prob[2])
            alg = 3;
        else
            alg = 4;

        do{
            redo = 0;
            top_block = currentMatrix[nextBlockStack][currentSize[nextBlockStack] - 1];

            if(top_block == nextBlock){
                remove_target(nextBlock, nextBlockStack, currentSize, currentMatrix, currentHeight, currentMinWidth);
            
                if(nextBlock <= numRemove)
                    redo = 1;
            }
        }while(redo == 1);

        if(nextBlock <= numRemove && m < guess){

            switch(alg){
                case 1:
                    destination = get_lowest_stack(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth);  
                    break;
                case 2:
                    destination = get_min_blocking_stack(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth);
                    break;
                case 3:
                    destination = get_ENAR(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth, nextBlock);
                    break;
                case 4:
                    destination = get_min_max_stack(nextBlockStack, currentMatrix, currentSize, currentHeight, currentMinWidth);
                    break;
                default:
                    break;
            }
            //dex_index++;
            
            if(destination == -1){
                m = 2*guess;
                moves += 2*guess + (numRemove - nextBlock + 1);
            }
            else
                realocate_block(moves, destination, nextBlockStack, currentSize, currentMatrix, currentHeight, currentMinWidth);
        }
            
            

    }
     if(nextBlock <= numRemove)
        moves += 2*guess + (numRemove - nextBlock + 1);
    

   
    s.ofv = moves;
    
    s.objs.clear(); 
  }
  //6 pros alg, key empty pro  empty value, 2 pro ignore empty
  int getDimension() const override { return guess + 4; }
  int getNumObjectives() const override { return 1; }
};

REGISTER_RKO_PROBLEM(TemplateProblem)