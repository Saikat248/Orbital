//
// Created by Saikat Roy on 29/08/25.
//

#ifndef ORBVIEWWINDOW_H
#define ORBVIEWWINDOW_H
#include <string>
#include "DefaultViewWindow.h"


class OrbViewWindow : public  DefaultViewWindow {

    /* Set up the constructor for the class
     * This is the default molecule viewer class. We need the following to construct this class
     * xyzfile path, sphereMesh, atomModel, bondMesh, bondModel, shinyShader
     * For now test with xyzfile path, shinyshader
    */
private:
std::string xyzPath;






    OrbViewWindow (const std::string &FilePath) {
        xyzPath = FilePath;
    }

};



#endif //ORBVIEWWINDOW_H
