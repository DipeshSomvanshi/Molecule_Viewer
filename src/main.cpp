// ========== main.cpp ==========
#include "MoleculeViewer.h"

#include <iostream>

int main(int argc, char** argv) {
    try {
        MoleculeViewer app{{argc, argv}};
        return app.exec();
    } catch(const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    } catch(...) {
        std::cerr << "Unknown error occurred" << std::endl;
        return 1;
    }
}