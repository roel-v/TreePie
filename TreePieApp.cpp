#include "TreePieApp.h"

TreePieApp::TreePieApp()
    : foundDirectory(0)
    , currentDirectory(directoryModel.Root())
    , session(*this)
    , created(false)
    , animate(false)
    , projectionWidth(6.0)
{
}
