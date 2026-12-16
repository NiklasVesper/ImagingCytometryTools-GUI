#include "PipelineWorker.h"

// The worker object itself is moved to a QThread by MainWindow; start() is
// invoked there via QMetaObject::invokeMethod / QTimer::singleShot.
