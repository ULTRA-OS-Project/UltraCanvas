// UltraAI/adapters/marian/src/MarianModels.cpp
// Version: 0.4.0 - Japanese and Chinese; MarianLanguageOf
// Version: 0.3.0 - 21 more languages
// Version: 0.2.0 - several addresses, tried in order, a release of UltraCanvas first; waits when a server asks to come back later
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "MarianModels.h"

#include "../../../../UltraCanvas/include/UltraCanvasDataFolder.h"
#include "../../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraNet/UltraNetHttp.h"
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <iterator>
#include <sstream>
#include <thread>
#include <utility>

namespace UltraAI {

namespace fs = std::filesystem;
using Marian::ModelFileEntry;

namespace {

constexpr const char* kBridgeLanguage = "en";

// The one list of the models: scripts/fetch_translation_models.py reads it
// from here. The hashes are those of the files Mozilla publishes.
constexpr ModelFileEntry kModelFiles[] = {
    {"ar-en", "model.bin",
     "d66f948a-452f-45d4-adc1-e9cb9acb8766.bin",
     31561787, "7b7af0282dc5f4d8805b9a298c2fa828967e3f09ca10f1942ebeea0b2cfc12fa"},
    {"ar-en", "vocab.spm",
     "2dc6ab68-1f3e-4149-9c7c-d3dc1e6f70c3.spm",
     860035, "51b4ee3f828d10015464523d0b4f5a6c086b0b2a9bde716a581001cf6c260366"},
    {"ca-en", "model.bin",
     "4b691a87-59f0-46e1-b609-fb6d687199f2.bin",
     31561787, "b7f9c70823052f60c257eb1c4eff893abea3648aa9d1c23c8774e1e5ef061434"},
    {"ca-en", "vocab.spm",
     "2a2ebc69-f213-4c69-8721-80ef9e6bc2e9.spm",
     810273, "6d22da90905873c2793d0805e34e5c27901b16e7e7a7a427696696f67dfe1f0e"},
    {"cs-en", "model.bin",
     "23af171d-0de1-4d96-a495-c9aa5a0b503d.bin",
     31561787, "c815273b31074492eaab0ccd78d33d7ac16f94088707ab2492abaedcb9ee0b75"},
    {"cs-en", "vocab.spm",
     "862ea69e-6c5e-4a6f-91a4-16d797f8c8aa.spm",
     815154, "ee4b8ce15c8e1237c5f7a2d04741341beb0a5d5c09820f7ec08f13ee2b212755"},
    {"da-en", "model.bin",
     "80b27539-da6a-4e69-90b5-138975866a2d.bin",
     17141051, "2c1ace24220c905404bbb1de14bfeda8a391ef8d6c56f3b193a9d3e340d99b12"},
    {"da-en", "vocab.spm",
     "492756d4-6932-4465-9ebf-dd402fb2e487.spm",
     796018, "b9392fcd9c53b802628d33a160f6eb52ca3d25a07ec9e015ab93b6bd5c7e8033"},
    {"de-en", "model.bin",
     "f44b1b1b-9df6-4ece-971e-0e5ce96fae54.bin",
     31561787, "3e6f7c2c2425d10824797270b382bee718ff34af2cab9308841c82ca46dc6f20"},
    {"de-en", "vocab.spm",
     "8ad4d93e-21e6-4862-81d5-c1c3a7d0767b.spm",
     810073, "69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c"},
    {"el-en", "model.bin",
     "027aaa60-3ef8-437d-a9d2-fb6b801e72a4.bin",
     17141051, "0a43c3716156061494d995d0c88113e789f8d919e0c88a15bc1ad360e0482a8c"},
    {"el-en", "vocab.spm",
     "423d004f-9f48-46a0-b320-1d8456cbdc63.spm",
     894960, "e1a1298cc2cf3968f3d7cc3b36bc463a4e1bf154272e8fb2f15142b54edc4349"},
    {"en-ar", "model.bin",
     "e282aa49-a77e-466e-b1b7-f98f34a9ea58.bin",
     31561787, "ae659d7045fc2e5d6ba50583586a5d94ee4358d92c019847e37b57a0e627faa8"},
    {"en-ar", "vocab.spm",
     "793d9667-7929-4375-855d-96bbed2f113d.spm",
     863591, "8d93c54aa5e2044c416ec680b5ff9af0227bd698521666e8b1a1ea1b041fbae8"},
    {"en-ca", "model.bin",
     "deeec29e-faaa-4273-bef6-2827edf193f6.bin",
     31561787, "735881c99ff303e55eb2e92a3b86762523d5dd1a4797b2574b851062051426ee"},
    {"en-ca", "vocab.spm",
     "6f3f4782-5c23-4f61-bcd5-3234441c59e6.spm",
     810653, "64ebcb5f6cb5a954ced615e48a44a85e77a644e4910544014b299b8ee0fa1b1f"},
    {"en-cs", "model.bin",
     "6dc79644-4994-4816-8d12-418b11df69ff.bin",
     31561787, "1d7855f91c3e2b8ef79fbea62707d46ceb8a1ad01834ef6dd500f32a7006cc2c"},
    {"en-cs", "vocab.spm",
     "008ef5e3-4ba0-4d97-9dd6-5898c7348e28.spm",
     815154, "ee4b8ce15c8e1237c5f7a2d04741341beb0a5d5c09820f7ec08f13ee2b212755"},
    {"en-da", "model.bin",
     "b832f3bb-5961-4c78-93de-509b9c750abe.bin",
     17141051, "0157ed1162dd5a7a0fc6a3cc86014ec21cb47a8febf77164df24d8921270bb29"},
    {"en-da", "vocab.spm",
     "8dbcff2f-5e41-4163-adc5-5e5caea9b675.spm",
     795349, "b06349522bf053e4a6f01efc4d1450e4fe35717a938a82831988c087229c9619"},
    {"en-de", "model.bin",
     "23db71e7-b6d9-45eb-a47d-0290d7d8ef63.bin",
     31561787, "8df29d9494d19f47fd5d97c6a73474c6f657e9f81c1a607c431d02befdf3810f"},
    {"en-de", "vocab.spm",
     "261225ea-5a52-455b-981c-7d09c6e6da3c.spm",
     810073, "69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c"},
    {"en-el", "model.bin",
     "26dead91-e46c-442c-85d0-a6fe13fad55a.bin",
     17141051, "724b358d399c6b23444de36d76e9e2630c7024c29d9e617323b820a11631535a"},
    {"en-el", "vocab.spm",
     "79a76f88-a4c4-4b1d-b726-15c6a60bebcc.spm",
     896168, "0ffc5569d7f400f03539c5fc3e28ff35f1d0381eba0ec866c44aef0c26f3ce5e"},
    {"en-es", "model.bin",
     "a4ba0e94-16de-4058-9a44-5bbbbb3c8640.bin",
     31561787, "3b1c399511c01c84c36fae5c0524df44096288efdc8236e182b5c97d7ad2244c"},
    {"en-es", "vocab.spm",
     "170634fd-511a-4a28-b723-0a1025c67feb.spm",
     816054, "5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad"},
    {"en-fi", "model.bin",
     "b23aac5b-1f93-407d-be1a-aff19bcd86b4.bin",
     31561787, "88b0caa4cc6980d632801cb2b1950748f1dc43ad2ac83678917ad86c720b5cdd"},
    {"en-fi", "vocab.spm",
     "f98de766-1b61-4245-83f3-0d300232ebe4.spm",
     818770, "6a866911427f2916609ae89c7f2f04a78de3fdd8aa183039ecba986635d4f246"},
    {"en-fr", "model.bin",
     "e0d7f3ee-163a-4b0a-8e44-8b208b39477d.bin",
     31561787, "6322e296d4fecfe395a8d5723da4ec37ecbe6d7613bb1dfcf4b28e2a47498b68"},
    {"en-fr", "vocab.spm",
     "c7c1bcf3-71f6-425a-a6ed-403bd9a0a759.spm",
     814404, "783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a"},
    {"en-he", "model.bin",
     "507ad0e2-1a10-419f-867c-04bb09c4566b.bin",
     17141051, "e37ac6e6f131704c85deb94a657aa20afbb44db2879f44aec9c33a34f4467587"},
    {"en-he", "vocab.spm",
     "bf209be5-23fb-476e-91dc-ad902de664a1.spm",
     845017, "672b334afa84011200fdaee02c2fc7810910c35ae9ea7619be073c851703ce9e"},
    {"en-hi", "model.bin",
     "32ad63e2-0283-4c87-8fa8-d843c322c87b.bin",
     17141051, "18682fa6aa1c1b2f78a6fcbcb354755094d623e65436ef7821720c5213e11a49"},
    {"en-hi", "vocab.spm",
     "5d4cb145-1f61-4913-973f-d7643c06b917.spm",
     925360, "8017cbf812bae400794c424699b89de90db06ac7a4ca67a420013a9f68b270c1"},
    {"en-hu", "model.bin",
     "20260831143551--daed5bc9-2f4d-42c9-9762-4fbedec7ca80--a6957748-3ebd-4d43-82c0-ab7e7ad3e67d.bin",
     31561787, "0c42f56edca74b3f732a74c64553c47d0005b50cf095f43024601985fab5d461"},
    {"en-hu", "vocab.spm",
     "20260831143546--2ab0221b-e8b4-4784-a6bd-ee4ae4344c35--d6f29656-f614-49c1-ad8d-75076a588832.spm",
     832855, "8c3038afc15c5a3f7bb3c6fc4c4962907632b6f6d0ce7444974504bef19ef57b"},
    {"en-id", "model.bin",
     "0d494914-73de-49af-804a-a4bd443f0554.bin",
     17141051, "f81f13eef703a4e0650ffc3138a0f4bab7b6c8bfd173ef1b7bda68d16b8bc7e8"},
    {"en-id", "vocab.spm",
     "6c49d51b-167b-4bdc-aab8-2abe32105529.spm",
     773211, "61bc7db24d3b6de638a02a280580a273fe0c942ecbe8a8204b2f81978211db22"},
    {"en-it", "model.bin",
     "29ae0d70-5e37-49e8-8da6-3e2c58da61d1.bin",
     31561787, "248f47568788ecc351da7e5e07064d4153b4f71e011364ae2c931ffeec4d1cc2"},
    {"en-it", "vocab.spm",
     "d9d5ffa9-b919-4491-9ab6-3dec34459768.spm",
     812724, "3ef0211d4ae6db21440892f180f2019fe2bfc110a330ffa9d2eca9665e4f2bc5"},
    {"en-ja", "model.bin",
     "4e19636e-4644-4072-8a05-9ef695d4a3ae.bin",
     43849787, "59ae659f9bb63e4f81f474fe3c03d3f4499434b5f9e779fab7c12a45f31fd562"},
    {"en-ja", "srcvocab.spm",
     "cdea5422-fe0d-4941-a653-ca090423e8f8.spm",
     796275, "970c98d174fc01e0339fbabbf45af36a4be3f26f819ec1a5ea1189f71e091889"},
    {"en-ja", "trgvocab.spm",
     "5c1a663f-5736-4100-b681-c6737fe79cb5.spm",
     827144, "3b3d9f8f3a034d98d0a476f1794fa79c01e4e98a967ceb6777a66ba2d03ec1e1"},
    {"en-ko", "model.bin",
     "4041be52-9e75-41f1-9d4f-04801f112553.bin",
     59504955, "1c310a79b61b8824b2eb26b045db043d92722f3e66ea06998f7c89f48da9f6bc"},
    {"en-ko", "vocab.spm",
     "2143a895-2f68-4f00-8ebc-40c9563f304d.spm",
     1406926, "709bf0e425345e0e92ce41ed84348a1296a2107c92bdb6624404450ffecbd1f9"},
    {"en-nb", "model.bin",
     "20260522192648--58c9706b-c41c-4717-813b-a1140166c93c--2253e5e8-c1f4-4bed-8046-4054e5315ba3.bin",
     17141051, "78429eb7f544361061c9d9ec2f0872adf30b76e4c9ef3dbaab1210a0f2aa19b5"},
    {"en-nb", "vocab.spm",
     "20260522192642--b1c57385-f3cf-4e06-a95c-3fa639f9bdcb--0f8e2778-c18e-47ac-9d85-21d991acc7c4.spm",
     802190, "cad75f2c3eccb9545b571ca32f235e6ffaae6d8a77bfa808cf8068948c421f10"},
    {"en-nl", "model.bin",
     "f0f9326d-b77a-4c9f-92ac-2c9bc62e16bc.bin",
     31561787, "7e8402da61972dc2fdcf7147c7f1e12f7916a6d9349514ee7a731288357575a9"},
    {"en-nl", "vocab.spm",
     "aea15ce7-3431-4186-b922-29b3f5d687ee.spm",
     807708, "c09588ca5662b230ed65bd39a07f58d9f7dd21c3a19e4aeb1bff39bf3b297c56"},
    {"en-pl", "model.bin",
     "640bd7ef-a977-417f-903c-00b5217cb7de.bin",
     31561787, "b0b59716bcc8f46b8dc6ab5c32a2732acaad42a5a6d9ae9b472526a1bb0d71d4"},
    {"en-pl", "vocab.spm",
     "dd8a3019-bd2f-405e-b95d-0cce7a29be2d.spm",
     821612, "2000f182efa8ce5f69bc3f9e574666b5bc2c0af684eedd32f69d15aa9021ea85"},
    {"en-pt", "model.bin",
     "357d1004-e004-4f93-bbb5-b6b90641e9b4.bin",
     31561787, "07892fd2544ee79dcb643615d8f2debb9793fae16842e87c328e27a3dd26a770"},
    {"en-pt", "vocab.spm",
     "e5688e52-a5c1-458b-9dbb-459fdcec0b7d.spm",
     816726, "d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def"},
    {"en-ro", "model.bin",
     "f12620b2-d705-4d7a-82e0-e16f0aa29d74.bin",
     17141051, "aa98c415e5beb1c5ee2f7d2508a3bbba949be223d7d9e5e1788ad0ae8598dda5"},
    {"en-ro", "vocab.spm",
     "41f055b0-76a8-4dae-a18c-44d8c1293bf0.spm",
     801522, "d89eedf6cbbcb30d7ed4b0b092189196ac2b010ec0c3ede33a6676b17ea1c95e"},
    {"en-ru", "model.bin",
     "a6257317-71eb-4ca0-83ce-279c77f7b613.bin",
     42992955, "0ef9a209c5edc46692750e7505b3695655b1c7c3ec73058b641201ef18c481ce"},
    {"en-ru", "vocab.spm",
     "fcd0f93e-defa-4990-9592-370fb368e81d.spm",
     904455, "56ee63e14e8cb926c394242adc3ed7cc602644c3d33058cff2ce2959d52a6258"},
    {"en-sv", "model.bin",
     "15a011f5-97aa-4153-acdb-b3235bb27e77.bin",
     17141051, "65ea0db8e658435846f297384face62dbf1804cfc92de8388b0e368e6ecc25a7"},
    {"en-sv", "vocab.spm",
     "080a36dd-80d7-442e-a682-ffc7c581b979.spm",
     793868, "ff7e366ff4228107e58d76ca348e7dea2eb325452363d68e0047e97fb483e40e"},
    {"en-th", "model.bin",
     "20260522192810--5cccab3e-c1fb-4de9-b2a1-607dc2280cb2--f3cb18dc-47f6-4ad8-bede-9319e0e6c88c.bin",
     31561787, "80e326097655fca75f841130da3338a849aa245374e1616448bcf37b9523a05a"},
    {"en-th", "vocab.spm",
     "20260522192803--a787bf34-c470-405e-a69c-83fa1f38afe4--bf006223-e68d-4785-b86a-040edbb6a6a4.spm",
     993517, "5deff7093d558768f8c22406449202e27595f023cc383a2b66beed240ed46443"},
    {"en-tr", "model.bin",
     "f48948a5-06b1-465b-a0dc-ea1a1a52323d.bin",
     17141051, "ea3cd4ee09de190df265c78d84260e277a9a8a3ddff05eb55d72afe7fc0fdbf4"},
    {"en-tr", "vocab.spm",
     "462a6fc1-0f2d-4b61-ae3f-147bd9f9d588.spm",
     798793, "a220363d60391f7ce3df8ec9785424dbc00c24d5786d1a4308cf8ca3ed3385c2"},
    {"en-uk", "model.bin",
     "6c69578a-1f77-44ce-993d-4d37c81e081e.bin",
     31561787, "ed8bb4a811e1c45a259e91052080d25e5c8b4e2df0e59cb1521c04a57855ef97"},
    {"en-uk", "vocab.spm",
     "ffea5811-fcfe-486e-8812-6284bd33ee3a.spm",
     922077, "4dd6a91feff71e745395dcc0d52f885848ca0d843d5f70628ca51b3be1b70b45"},
    {"en-vi", "model.bin",
     "20260522192834--e5c737d0-a39d-4bb8-8832-2bcc5ef45e5c--991fc4d6-87c3-476d-b879-ddeff0b6cae0.bin",
     31561787, "04fa6044593a404c2aa02b3096f203880852df6f8f41e5eb966ed9f2b4366737"},
    {"en-vi", "vocab.spm",
     "20260522192839--8cf85580-732e-484a-8b75-7417bbef3c69--a5f5c4c0-3c8f-452d-ba95-68948247d1a4.spm",
     785200, "76daa9a49e393e50c865c889290e4dc36e9453e5e1ec9df7b9f3bc39ea782537"},
    {"en-zh-Hans", "model.bin",
     "a7ff7d5e-e67e-406c-a34b-a7edea35b10e.bin",
     43849787, "4e5accc141373565ddc8fa1565bceaa8d0c3482a82cab8131c719ebcc6c2157c"},
    {"en-zh-Hans", "srcvocab.spm",
     "ea98c52c-58dc-45d5-af23-38f2b029d020.spm",
     806952, "bd9b65504acc6d9726dd281f7defc2adb7c2c22d0688fe2f84697de25197c8c5"},
    {"en-zh-Hans", "trgvocab.spm",
     "bddbda68-d4d2-4317-a0a1-119caa47525e.spm",
     772004, "aded6993c36e440284d11cec3f6b8aef9c0e43188a772d80be342a713adf223d"},
    {"en-zh-Hant", "model.bin",
     "20260522194155--76d2a34e-7ef2-4829-ac1a-a1319b852dc5--72be7771-db83-4218-bec5-44f021cbf00b.bin",
     43849787, "559ab90d723a58c1f1e2ab7cc12137bc667af5ba3e325e3eb30b5cdc930db520"},
    {"en-zh-Hant", "srcvocab.spm",
     "20260522194144--b93467f8-2c0b-43f4-a662-19cae5c7f899--ae44a945-6ed0-44d2-88ac-d4b9c25f6c3a.spm",
     803694, "2266df70492162a249ab1c0154f929bd6098b246544c666c1a0d5a24dde7d2ea"},
    {"en-zh-Hant", "trgvocab.spm",
     "20260522194157--52f509a0-ac8b-48bf-ba9f-0c61a064a00a--85418cc0-208e-440b-ac6f-c56d242ca430.spm",
     751671, "22b91a4436d70b91ab8777c677252ab5fae2bc284d71f977df5206c110e3444c"},
    {"es-en", "model.bin",
     "d7256ea9-7731-4f15-866c-62998eef93b9.bin",
     31561787, "4aed7734152ae0045d1a69ae49c86cfda18f53c61f90e95e1d1de1c7c7c3b033"},
    {"es-en", "vocab.spm",
     "8695cc3d-7897-4c29-808b-bc983a93d1cd.spm",
     816054, "5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad"},
    {"fi-en", "model.bin",
     "53159619-d082-4a0a-95c3-48b5765bee9b.bin",
     31561787, "e3887341f18bcc7787d9b59eb1229b56eefce18d49b7ebf1e62c55d65a377321"},
    {"fi-en", "vocab.spm",
     "473d4127-c4ad-4e55-8263-15be0bb60985.spm",
     818770, "6a866911427f2916609ae89c7f2f04a78de3fdd8aa183039ecba986635d4f246"},
    {"fr-en", "model.bin",
     "8ef78b1c-df6c-49fc-8cae-cf8c0c2a6630.bin",
     31561787, "15f997bc0d13808b0b0fbd0786e684a3c8a52adcd8071844b76123fdacbf2b90"},
    {"fr-en", "vocab.spm",
     "11ecb9da-60dd-4b39-aa12-27883099294b.spm",
     814404, "783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a"},
    {"he-en", "model.bin",
     "eb972efb-b367-4196-b695-ff7dc92272a6.bin",
     17141051, "7291cab3ec483b8cf524da96201fe947dca8c550132be21a06badeb946b5c079"},
    {"he-en", "vocab.spm",
     "b8975592-4c98-4b56-8111-83125b8200d1.spm",
     845177, "45f5d413b9208c5f24340ab0e20a63604a572784d289baa2d788deea946f79a2"},
    {"hi-en", "model.bin",
     "fe8b6e35-403a-493d-996a-4842e86cf9b7.bin",
     17141051, "c82fd6ed3794b79fb9dde0718a22324502a408a9eca73497b5d0a4b8024ec6de"},
    {"hi-en", "vocab.spm",
     "ab2371ea-810c-4dcb-bedf-35fb9e07696a.spm",
     925436, "9cbc02094ac2ebd75211b3bb6789a9d6fa112ce3c08e897f1645f18b21fbab00"},
    {"hu-en", "model.bin",
     "20260831143505--c63620be-c458-447d-8b75-1058b05837e9--1d4991e8-28d8-461e-bd3c-113346031961.bin",
     31561787, "477d9ff69eaaf692e9c87b5bad681748f56da2f81b0dd393665c90f5d6f7d55e"},
    {"hu-en", "vocab.spm",
     "20260831143459--515afde6-549a-4d16-832b-8175323fa6aa--125e236b-decd-4454-b58c-6003fdcf2c09.spm",
     832895, "77f61965a24b93eef9805d32049791b05fdc351ec4b3dfb938995f947390149c"},
    {"id-en", "model.bin",
     "411195b7-3320-4390-87b8-47efed847e45.bin",
     17141051, "eeed3d8c2c78ec7011b31b2419e1d2dfdf2a7cc0ee0dbb1fcd164c934cb5d328"},
    {"id-en", "vocab.spm",
     "a166d34f-91f1-46aa-bd74-3f0698cade5d.spm",
     772941, "a2dd1462abd17cccbbf3fefc562131f06b293f8ff6a5efad73ebb0176810d835"},
    {"it-en", "model.bin",
     "a6e3de84-6612-4546-a4ef-b658ee23ca08.bin",
     31561787, "21b70978ce2f3b4da7a06b5de86a09abe3acd30b9eee1b2ebb3582b9bad790bf"},
    {"it-en", "vocab.spm",
     "51b5a437-9daa-481e-a9bc-311f2b3f490c.spm",
     812724, "3ef0211d4ae6db21440892f180f2019fe2bfc110a330ffa9d2eca9665e4f2bc5"},
    {"ja-en", "model.bin",
     "48d2ba29-c156-44b6-be26-d7ae1192a01b.bin",
     59504955, "a9bf800679bba570520e1161d7b4fbfcb957add32ca35812134add85689752ad"},
    {"ja-en", "vocab.spm",
     "ca178452-791a-489e-ba83-b90b9bfe6665.spm",
     1443222, "5cb217758bae05877bb3f0c2f612e4e7c1e4cb03c10db11f4a47098d7ae62919"},
    {"ko-en", "model.bin",
     "df186f1f-866e-4a67-af59-6470c3677938.bin",
     59504955, "1c902d6f7a8d7e3efe6ff4f7d4960a369957bca4ce2ce4a6e8572c231d525090"},
    {"ko-en", "vocab.spm",
     "b82773e2-0043-4160-86de-310155d111fb.spm",
     1410063, "1c72b740ab793cdc3a8f16913dd6b4e806c77421077dd2d85edeb7be38418598"},
    {"nb-en", "model.bin",
     "20260522193045--9feb1537-4a06-4fe2-b680-186a24793b29--0963f0ba-1574-4da9-aac8-ae8ae8a3ff3b.bin",
     17141051, "00ab7b969156f6c948be59dad4755e47a24eeb31aa39f02f1de7bce43081cc2a"},
    {"nb-en", "vocab.spm",
     "20260522193032--70cbb53a-bdad-427b-835f-86aa7bae1ff9--783b30c6-7de5-4b7c-b434-896416277f4e.spm",
     802367, "23eb1743070efac5a447f4f72aafda69b1985af272cece85a2f0bb08e6fcdeef"},
    {"nl-en", "model.bin",
     "71841772-36c8-483a-a3a2-4564aa55aa7d.bin",
     31561787, "ff987741ff15a5d94fff16cbef28f2b0a85a6e9547d982fad60ac09d16d11270"},
    {"nl-en", "vocab.spm",
     "fdbc9d1b-0246-4405-a57f-28fd41b734f7.spm",
     807708, "c09588ca5662b230ed65bd39a07f58d9f7dd21c3a19e4aeb1bff39bf3b297c56"},
    {"pl-en", "model.bin",
     "dd8a7ab8-b12f-4ad4-8827-0922510df232.bin",
     31561787, "06dbab3baa3bbceab746bc6a3bba807878f38536382c03acddf59d3edf3b5d94"},
    {"pl-en", "vocab.spm",
     "47b0f4cd-7d3c-4cf5-b7b4-0aecfbdc51f6.spm",
     821612, "2000f182efa8ce5f69bc3f9e574666b5bc2c0af684eedd32f69d15aa9021ea85"},
    {"pt-en", "model.bin",
     "6a2cb71f-cf08-431a-a4a2-22e450750408.bin",
     31561787, "7b854f1ec5a485dd33efd7c1bc01dd7d5a57f566957c5e47722af333f0ce9157"},
    {"pt-en", "vocab.spm",
     "9f79e7dc-18ca-4ee7-ad79-2935e46b7d9a.spm",
     816726, "d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def"},
    {"ro-en", "model.bin",
     "5e717d94-7c4e-4fd6-af34-63e3c29682af.bin",
     17141051, "e7542557fc6dbafacddae7b48e67fcdb07bd67b3fb55a76139edf366eca5dbdb"},
    {"ro-en", "vocab.spm",
     "6cfea415-f0ff-47d7-ac93-5450bc92f0aa.spm",
     800832, "2a690fbcd1b79bc9b99c43d582252720e0900245c82ecc813c8eb05cf063fd0c"},
    {"ru-en", "model.bin",
     "20260901210056--9781ee2a-d15e-4fe8-893d-687193373fff--37b65106-c6cd-4ed2-a28e-3acd72725429.bin",
     31561787, "aa0efa194b3dbd2da129ba0b8db8ef139126cb0914e57072f62061294746f1e2"},
    {"ru-en", "vocab.spm",
     "20260901210058--222363ca-4a98-48a9-9162-65acdffc2572--ba370dc8-709d-42cd-b68c-83b912bd3e38.spm",
     952371, "de8af5f87e231ee4016cec4bb482e6b584cb1ca34dcb624fc7b8398f25bb35df"},
    {"sv-en", "model.bin",
     "c9320d7a-0b85-444f-8b8e-4b83ddf86cbb.bin",
     17141051, "92d79e2725718b84aed486473bdfcbe6bba3e7094922d4bead8a121cfa346372"},
    {"sv-en", "vocab.spm",
     "60d6442e-ef60-4074-b1b3-330b916d619b.spm",
     793049, "93427195fac4125722ed778707478ef78cb77b3fdf1ed5b93bee9fd36e30a8ec"},
    {"th-en", "model.bin",
     "20260522193109--d9494dd9-d382-4b84-b600-1445bbb07847--7bfb305f-f514-4d81-b390-f8bc76b5b461.bin",
     31561787, "f70a501324743668b031bee19cd001a66839e8e5dfc0b4a1c44d5ea99d4e8d66"},
    {"th-en", "vocab.spm",
     "20260522193057--0dcc1a4a-ca77-43fb-a034-ebc94de8f247--73cdb249-b2b2-44f6-85b4-cd3a2f8c5607.spm",
     995429, "b625d3dcdfa2b4bbec496c9a0a30d169c917464ac5ea75506c0699972fea95f0"},
    {"tr-en", "model.bin",
     "553d0a23-6940-49f5-8b2e-155b08897db7.bin",
     17140836, "bd18594ac5a7f1d9997e7ea5bd80272082219cf8b1ce604766e4f207eb86abbf"},
    {"tr-en", "vocab.spm",
     "b99302c1-af69-4781-930f-d8dec82b8ec9.spm",
     811353, "ed328e589a3ccd70fd3ce7773fc3c01d8b7b18c687464cacf17fd40a8c0daadd"},
    {"uk-en", "model.bin",
     "31e03e41-af47-4de2-9420-f6fd206e0114.bin",
     17141051, "2e7b8bc9d2569d8b4ae244e964cdc343a0aa3735cc83ecb664be84a37cb45f48"},
    {"uk-en", "vocab.spm",
     "3155c3f0-b486-40f3-bfdd-1b3b734cc171.spm",
     886410, "8b51480dfc4ca2d7a08d2bfdaa9e57353ca97e6cf3d5f9aba4c0179d3665bfc0"},
    {"vi-en", "model.bin",
     "ac5d5553-78cd-4b5a-846a-a51c07f148e3.bin",
     17141051, "de4bf2b9ffb4d910e32720ec3a43655fb6f4062ce5219332f824fc1bdca7a5f4"},
    {"vi-en", "vocab.spm",
     "e182522d-4844-453c-81ba-7360522f7c1d.spm",
     757250, "cb152765d1e71ea3cf96fdb339c764b7201be7b9ab32e20cfebcf16a20fc0939"},
    {"zh-Hans-en", "model.bin",
     "052699bf-6f88-4c74-bb14-e49a943b4f59.bin",
     59504955, "3535442962ec8f4a553cc19b206befcac689ee9cddaea44fa91e21527fc30ac2"},
    {"zh-Hans-en", "vocab.spm",
     "88a4925d-ff4a-4c76-8813-95e2ac600b14.spm",
     1359697, "dff594318ab7d8b7b60b844ab98ebe6b932ae8045fab15235404c787715965b3"},
    {"zh-Hant-en", "model.bin",
     "20260522194230--6ca6db97-6bce-4110-981f-350e15965675--8323efd2-43e9-4886-9f60-35870d1744ea.bin",
     43849787, "0aee91790894458f5d367551f6edcd4c9cb97852c34f221bcbf9f4701ebcf0cd"},
    {"zh-Hant-en", "srcvocab.spm",
     "20260522194213--ad6a9ed2-06ed-4c72-b6ba-aa4492bd582f--72fab356-41da-4bd6-a22c-aa5456ba3ea1.spm",
     769669, "5cc6a76611dbf86219f109141533606b15ecb34eee83673bb86b2c16b14734db"},
    {"zh-Hant-en", "trgvocab.spm",
     "20260522194217--5e1d7df1-80a8-4142-ae9d-0ff51b8c2fbc--5e39a274-9805-4d87-a950-39b3d95aac93.spm",
     812572, "7bf002db37c10d3b114cc5588d7fdcb16c57d0fd1e2c34354c22cc9f0b6c3c29"},
};

// Where the files are, asked in this order: each address followed by "/" and
// the third column above. scripts/fetch_translation_models.py reads this list
// too, and its --copy makes the folder for a further address. Mozilla's own
// host is there for Firefox, not for other programs.
constexpr const char* kMirrors[] = {
    // Our own copy. .github/workflows/translation-models.yml makes the release
    // named here from the list above when `main` has none of that name. It is
    // never changed: with other files above, name the next one here (-r4 ...).
    "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/translation-models-r3",
    // Somebody else's byte-identical copy, pinned to one revision.
    "https://huggingface.co/seungduk/bergamot-translation-models/resolve/"
    "04f683efab044e5679099c73099dbef92e778dde/main-workspace/translations-models",
};

constexpr int kSleepStepMs = 100;
constexpr int kFirstWaitMs = 3000;      // when the server does not say how long

Error MakeError(ErrorCode code, std::string message) {
    Error e;
    e.code = code;
    e.message = std::move(message);
    return e;
}

fs::path FileOf(const std::string& root, const ModelFileEntry& entry) {
    return UltraCanvas::PathFromUtf8(root) / entry.direction / UltraCanvas::PathFromUtf8(entry.name);
}

// What has arrived of a file, kept so that the next try goes on from there.
fs::path PartOf(const std::string& root, const ModelFileEntry& entry) {
    const std::string name = std::string(entry.sha256).substr(0, 32) + ".part";
    return UltraCanvas::PathFromUtf8(root) / "downloads" / UltraCanvas::PathFromUtf8(name);
}

// The files of a language: both its directions, to and from English.
std::vector<const ModelFileEntry*> FilesOf(const std::string& language) {
    std::vector<const ModelFileEntry*> files;
    for (const ModelFileEntry& entry : kModelFiles) {
        const std::string direction = entry.direction;
        if (direction == language + "-" + kBridgeLanguage || direction == std::string(kBridgeLanguage) + "-" + language)
            files.push_back(&entry);
    }
    return files;
}

bool IsThere(const std::string& root, const ModelFileEntry& entry) {
    std::error_code ec;
    return fs::is_regular_file(FileOf(root, entry), ec);
}

std::vector<std::string> Mirrors(const MarianInstallOptions& options) {
    std::vector<std::string> addresses = options.mirrors;
    if (addresses.empty()) {
        std::istringstream named(UltraCanvas::GetEnvUtf8("ULTRAAI_MARIAN_MODEL_URL"));
        for (std::string address; std::getline(named, address, ';');)
            if (!address.empty()) addresses.push_back(address);
    }
    if (addresses.empty()) addresses.assign(std::begin(kMirrors), std::end(kMirrors));
    for (std::string& address : addresses)
        while (!address.empty() && address.back() == '/') address.pop_back();
    return addresses;
}

// "huggingface.co" of an address.
std::string HostOf(std::string address) {
    const size_t scheme = address.find("://");
    if (scheme != std::string::npos) address.erase(0, scheme + 3);
    return address.substr(0, address.find('/'));
}

#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
Error DefaultFetch(const std::string& url, const std::string& destPathUtf8, bool resume,
                    const std::function<bool(uint64_t)>& onProgress) {
    // Streamed to the file, with a limit on standing still and none on the
    // whole. The transfer ends when the check says so, on this thread.
    uint64_t arrived = 0;
    UltraNetHttpRequest request;
    request.url = url;
    request.options.outputFilePath = destPathUtf8;
    request.options.resumeOutputFile = resume;
    request.options.httpsOnlyRedirects = url.rfind("https://", 0) == 0;
    request.onDownloadProgress = [&arrived](int64_t now, int64_t) {
        arrived = static_cast<uint64_t>(std::max<int64_t>(now, 0));
    };
    bool stopped = false;
    UltraNet_SetThreadAbortCheck([&]() {
        if (!stopped && onProgress && !onProgress(arrived)) stopped = true;
        return stopped;
    });
    UltraNetResponse response;
    const UltraNetResult result = UltraNet_HttpRequest(request, response);
    UltraNet_SetThreadAbortCheck(nullptr);
    if (stopped) return MakeError(ErrorCode::Cancelled, "cancelled");
    if (response.statusCode == 429 || response.statusCode == 503) {
        Error error = MakeError(ErrorCode::RateLimited, "HTTP " + std::to_string(response.statusCode));
        error.providerCode = response.headers.Get("Retry-After");
        return error;
    }
    if (response.statusCode >= 400)
        return MakeError(ErrorCode::ProviderError, "HTTP " + std::to_string(response.statusCode));
    if (!result.success) return MakeError(ErrorCode::NetworkError, result.message);
    return {};
}

bool Sha256Of(const fs::path& path, std::string& hex) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_HashFile(UltraCryptHashAlgorithm::SHA256, UltraCanvas::PathToUtf8(path), digest).success)
        return false;
    hex = UltraCrypt_ToHex(digest);
    std::transform(hex.begin(), hex.end(), hex.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return true;
}
#else
Error DefaultFetch(const std::string&, const std::string&, bool, const std::function<bool(uint64_t)>&) { return {}; }
#endif

} // namespace

#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
namespace {

// The wait a server asked for, in milliseconds; -1 when it named none. (It can
// also name a date, which no server of files does.)
int AskedWaitMs(const Error& error) {
    const std::string& seconds = error.providerCode;
    if (seconds.empty() || seconds.size() > 6 ||
        !std::all_of(seconds.begin(), seconds.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
        return -1;
    return std::stoi(seconds) * 1000;
}

// One file from one address into `part`, checked. What was there before is kept
// when the address gives no file, unless it was no beginning of this one.
Error FetchFrom(const std::string& address, const ModelFileEntry& entry, const fs::path& part,
                const MarianFetchFn& fetch, const std::function<bool(uint64_t)>& onProgress) {
    std::error_code ec;
    for (;;) {
        uintmax_t before = fs::is_regular_file(part, ec) ? fs::file_size(part, ec) : 0;
        // As long as the whole file, there is nothing left to ask for.
        if (before < entry.bytes) {
            const Error error = fetch(address + "/" + entry.remote, UltraCanvas::PathToUtf8(part), before > 0, onProgress);
            if (!error.IsOk()) {
                // The words of a refusal (404, 429) are no part of the file.
                if (error.code == ErrorCode::ProviderError || error.code == ErrorCode::RateLimited) {
                    if (before > 0) fs::resize_file(part, before, ec);
                    else fs::remove(part, ec);
                }
                return error;
            }
        }
        std::string sha256;
        if (!Sha256Of(part, sha256)) return MakeError(ErrorCode::ProviderError, "the download cannot be checked");
        if (sha256 == entry.sha256) return {};
        fs::remove(part, ec);
        // Gone on from what was left of an earlier try: once more, whole.
        if (before == 0)
            return MakeError(ErrorCode::ProviderError, "the file downloaded is not the one expected; it was deleted");
    }
}

// Which of two failures tells more: one that passes before one that stays.
int Weight(const Error& error) {
    return error.code == ErrorCode::RateLimited ? 2 : error.code == ErrorCode::ProviderError ? 0 : 1;
}

} // namespace

Error Marian::InstallModelFile(const std::string& root, const ModelFileEntry& entry, MirrorList& mirrors,
                               const std::function<bool(uint64_t)>& onProgress) {
    const fs::path part = PartOf(root, entry);
    const fs::path target = FileOf(root, entry);
    std::error_code ec;
    fs::create_directories(part.parent_path(), ec);
    if (!ec) fs::create_directories(target.parent_path(), ec);
    if (ec) return MakeError(ErrorCode::ProviderError, ec.message());

    for (int waitMs = kFirstWaitMs;; waitMs *= 2) {
        Error worst;
        int askedMs = -1;
        const size_t count = mirrors.addresses.size(), first = mirrors.first;
        size_t tried = 0;
        for (; tried < count; ++tried) {
            const size_t which = (first + tried) % count;
            Error error = FetchFrom(mirrors.addresses[which], entry, part, mirrors.fetch, onProgress);
            if (error.IsOk()) { mirrors.first = which; break; }
            if (error.code == ErrorCode::Cancelled) return error;
            // The server that is ready first is the one to wait for.
            if (error.code == ErrorCode::RateLimited) {
                const int asked = AskedWaitMs(error);
                if (asked >= 0) askedMs = askedMs < 0 ? asked : std::min(askedMs, asked);
            }
            error.providerCode = HostOf(mirrors.addresses[which]);
            if (worst.IsOk() || Weight(error) > Weight(worst)) worst = std::move(error);
        }
        if (tried < count) break;
        if (count == 0) return MakeError(ErrorCode::InvalidRequest, "no address to fetch from");

        const int wanted = std::max(askedMs >= 0 ? askedMs : waitMs, kSleepStepMs);
        if (worst.code != ErrorCode::RateLimited || wanted > mirrors.patienceMs) return worst;
        const uintmax_t there = fs::is_regular_file(part, ec) ? fs::file_size(part, ec) : 0;
        for (int waited = 0; waited < wanted; waited += kSleepStepMs) {
            if (onProgress && !onProgress(there)) return MakeError(ErrorCode::Cancelled, "cancelled");
            if (mirrors.sleep) mirrors.sleep(kSleepStepMs);
            else std::this_thread::sleep_for(std::chrono::milliseconds(kSleepStepMs));
        }
        mirrors.patienceMs -= wanted;
    }
    fs::rename(part, target, ec);
    if (ec) return MakeError(ErrorCode::ProviderError, ec.message());
    return {};
}
#else
Error Marian::InstallModelFile(const std::string&, const ModelFileEntry&, MirrorList&,
                               const std::function<bool(uint64_t)>&) {
    return MakeError(ErrorCode::NetworkError, "this build cannot download (it has no UltraNet or no UltraCrypt)");
}
#endif

std::string MarianLanguageOf(const std::string& tag) {
    std::string folded = tag;
    for (char& c : folded) c = c == '_' ? '-' : c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    std::vector<std::string> parts;
    std::istringstream read(folded);
    for (std::string part; std::getline(read, part, '-');) parts.push_back(part);
    if (parts.empty()) return {};
    if (parts[0] != "zh") return parts[0];
    const auto says = [&](const char* part) { return std::find(parts.begin() + 1, parts.end(), part) != parts.end(); };
    if (says("hans")) return "zh-Hans";
    return says("hant") || says("tw") || says("hk") || says("mo") ? "zh-Hant" : "zh-Hans";
}

std::vector<std::string> MarianLanguages() {
    std::vector<std::string> languages = {kBridgeLanguage};
    for (const ModelFileEntry& entry : kModelFiles) {
        // From "zh-Hans-en" to its last dash; one from English says nothing new.
        const std::string direction = entry.direction;
        const std::string source = direction.substr(0, direction.rfind('-'));
        if (direction.rfind(std::string(kBridgeLanguage) + "-", 0) == 0) continue;
        if (std::find(languages.begin(), languages.end(), source) == languages.end()) languages.push_back(source);
    }
    std::sort(languages.begin(), languages.end());
    return languages;
}

std::string MarianModelFolder() {
    const std::string named = UltraCanvas::GetEnvUtf8("ULTRAAI_MARIAN_MODELS");
    if (!named.empty()) return named;
    return UltraCanvas::PathToUtf8(UltraCanvas::UltraCanvasLocalDataFolderRoot() / "UltraAI" / "translation");
}

bool HasMarianLanguage(const std::string& modelRoot, const std::string& language) {
    if (language == kBridgeLanguage) return true;
    const std::vector<const ModelFileEntry*> files = FilesOf(language);
    return !files.empty() && std::all_of(files.begin(), files.end(), [&](const ModelFileEntry* entry) {
        return IsThere(modelRoot, *entry);
    });
}

uint64_t MarianLanguageBytes(const std::string& language) {
    uint64_t bytes = 0;
    for (const ModelFileEntry* entry : FilesOf(language)) bytes += entry->bytes;
    return bytes;
}

bool CanInstallMarianLanguages() {
#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
    return true;
#else
    return false;
#endif
}

std::string MarianDownloadHost(const MarianInstallOptions& options) {
    std::string hosts;
    for (const std::string& address : Mirrors(options)) hosts += (hosts.empty() ? "" : ", ") + HostOf(address);
    return hosts;
}

Error InstallMarianLanguage(const std::string& modelRoot, const std::string& language,
                            const std::function<bool(uint64_t, uint64_t)>& onProgress,
                            const MarianInstallOptions& options) {
    if (language == kBridgeLanguage) return {};
    const std::vector<const ModelFileEntry*> files = FilesOf(language);
    if (files.empty()) return MakeError(ErrorCode::InvalidRequest, "no offline translation models for " + language);
    Marian::MirrorList mirrors;
    mirrors.addresses = Mirrors(options);
    mirrors.fetch = options.fetch ? options.fetch : MarianFetchFn(DefaultFetch);
    mirrors.patienceMs = std::clamp(options.patienceSeconds, 0, 3600) * 1000;
    const uint64_t total = MarianLanguageBytes(language);
    uint64_t before = 0;
    for (const ModelFileEntry* entry : files) {
        if (!IsThere(modelRoot, *entry)) {
            const Error error = Marian::InstallModelFile(modelRoot, *entry, mirrors, [&](uint64_t now) {
                return !onProgress || onProgress(before + std::min(now, entry->bytes), total);
            });
            if (!error.IsOk()) return error;
        }
        before += entry->bytes;
        if (onProgress && !onProgress(before, total)) return MakeError(ErrorCode::Cancelled, "cancelled");
    }
    return {};
}

bool RemoveMarianLanguage(const std::string& modelRoot, const std::string& language) {
    bool gone = true;
    std::error_code ec;
    for (const ModelFileEntry* entry : FilesOf(language)) {
        const fs::path file = FileOf(modelRoot, *entry);
        fs::remove(file, ec);
        gone = gone && !fs::exists(file, ec);
        fs::remove(PartOf(modelRoot, *entry), ec);
        // The direction's folder, when nothing else is in it.
        fs::remove(file.parent_path(), ec);
    }
    return gone;
}

} // namespace UltraAI
