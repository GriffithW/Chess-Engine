#include "weights.h"
#include <string>
#include <fstream>
#include "features.h"

void exportWeights(const std::string& path){
    std::ofstream out(path);
    for(int i = 0; i < feat::COUNT; ++i) out << evaluate::WEIGHTS[i][0] << (i + 1 < feat::COUNT ? ' ' : '\n');
    for(int i = 0; i < feat::COUNT; ++i) out << evaluate::WEIGHTS[i][1] << (i + 1 < feat::COUNT ? ' ' : '\n');
}

