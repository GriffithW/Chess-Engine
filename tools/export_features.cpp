#include "attacks.h"
#include "board.h"
#include "evaluate.h"
#include "search.h"
#include <fstream>
#include <string>
#include "features.h"
#include "transpositiontable.h"
#include "export_weights.cpp"

int main(int argc, char* argv[]) {
    if(argc < 3){
        std::cerr << "usage: exporter <positions.epd> <features.txt>\n";
        return 1;
    }
    evaluate::initPassedMasks();
    attacks::init();
    Board board;
    search::initLMR();
    std::string line;
    exportWeights("data/weights.txt");

    std::ifstream in(argv[1]);
    std::ofstream out(argv[2]);

    out << feat::COUNT << '\n';
    while(std::getline(in, line)){
        auto split = line.find_last_of(' ');
        std::string fen = line.substr(0, split);
        double result = std::stod(line.substr(split + 1));
        board.loadBoardFromFEN(fen);

        int stat = evaluate::evaluate(board);
        if (search::qsearchScore(board) != stat) continue;

        evaluate::Trace trace;
        evaluate::evaluateImpl<true>(board, &trace);

        out << result << ' ' << trace.phase << ' ' << trace.fixedMg << ' ' << trace.fixedEg;

        for(int i = 0; i < feat::COUNT; i++){
            if (trace.coef[i] != 0) out << ' ' << i << ':' << trace.coef[i];
        }
        out << '\n';
    }

}