## Apps/UltraCanvasStart/engine/StartSdk.cpp
a request the server does not answer is asked again, and a check it left unanswered fails instead of finding no archive

## Apps/UltraCanvasStart/engine/StartSdk.h
DownloadSdk and CheckSdkUpdate ask again when the server does not answer; SdkUpdateCheck::ok only when it answered every question

## Apps/UltraCanvasStart/ui/UltraCanvasStartWindow.cpp
"Newest SDK" says when the server did not answer

## Tests/UltraCanvasStart/test_plan.cpp
a server that does not answer is asked again, and said so

## Tests/UltraSocial/fake_http_server.h
status 0: the connection closed without an answer
