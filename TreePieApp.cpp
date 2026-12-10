#include "TreePieApp.h"

TreePieApp::TreePieApp()
    : foundDirectory(0)
    , currentDirectory(directoryModel.Root())
    , created(false)
    , animate(false)
    , projectionWidth(6.0)
{
}
