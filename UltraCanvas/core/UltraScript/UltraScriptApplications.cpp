// core/UltraScript/UltraScriptApplications.cpp
// Other applications in a script.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptApplications.h"
#include "UltraScript/UltraScriptInterface.h"

#include "UltraCanvasTextUtils.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace UltraCanvas {

namespace {

constexpr const char* kApplication = "application";

std::mutex& TransportMutex() { static std::mutex mutex; return mutex; }
std::shared_ptr<IUltraScriptTransport>& TransportHeld() { static std::shared_ptr<IUltraScriptTransport> transport; return transport; }
UltraScriptVisitor& VisitorHeld() { static UltraScriptVisitor visitor; return visitor; }

void CollectNamed(const UltraScriptNode& node, std::vector<std::string>& out) {
    // application("X"); in Natural and Classic also: application "X".
    if (node.text == kApplication || (!node.names.empty() && node.names.front() == kApplication))
        for (const auto& child : node.children)
            if (child && child->kind == UltraScriptNodeKind::Literal && child->value.IsString() && !child->value.Text().empty() &&
                std::find(out.begin(), out.end(), child->value.Text()) == out.end())
                out.push_back(child->value.Text());
    for (const auto& child : node.children) if (child) CollectNamed(*child, out);
}

} // namespace

UltraScriptApplications::~UltraScriptApplications() {
    UltraScriptResult failed;
    End(failed);
}

void UltraScriptApplications::AddTo(UltraScriptEnvironment& environment) {
    UltraScriptFunction f;
    f.name = kApplication;
    f.description = "Another application, by its name: its windows, buttons and menus, and what it lets scripts work with. It asks first whether this one may.";
    f.parameters = {{"name", UltraScriptType::String, "What it is called: \"UltraPaint\""}};
    f.result = UltraScriptTypeRef::Object("Program");
    f.run = [this](UltraScriptCall& call) { return Open(call, call[0].Text()); };
    environment.AddFunction(std::move(f));
    DescribeUltraScriptInterface(environment);
    names = &environment;
}

UltraScriptValue UltraScriptApplications::Open(UltraScriptCall& call, const std::string& name) {
    const auto transport = Transport();
    if (ToLowerCase(name) == ToLowerCase(own) || (transport && transport->IsThisApplication(name))) {
        if (ownObject.IsNull()) {
            auto self = std::make_shared<UltraScriptProgramObject>(own);
            self->AddNames(*names);
            ownObject = UltraScriptValue(std::static_pointer_cast<IUltraScriptable>(self));
        }
        return ownObject;
    }
    if (!transport) return call.Fail("No other application can be reached from here");
    std::string& key = found[name];
    if (key.empty()) key = transport->Find(name);
    if (key.empty()) return call.Fail(name + " is not running");
    if (const auto known = open.find(key); known != open.end()) return known->second.importer->Program();
    std::string error;
    Opened opened;
    opened.connection = transport->Connect(name, error);
    if (!opened.connection) return call.Fail(error);
    opened.importer = UltraScriptImporter::Open(name, opened.connection->Root(),
        [connection = opened.connection](const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& why) {
            return connection->Ask(verb, arguments, reply, why);
        });
    if (!opened.importer) {
        opened.connection->End(false, error);
        return call.Fail(name + " gave an answer that cannot be read");
    }
    return open.emplace(key, std::move(opened)).first->second.importer->Program();
}

void UltraScriptApplications::End(UltraScriptResult& result) {
    for (auto& [key, opened] : open) {
        opened.importer->Close();
        std::string error;
        if (opened.connection->End(result.success, error) || !result.success) continue;
        result.success = false;
        result.errorType = "RuntimeError";
        result.errorMessage = error;
        result.errorLine = 0;
    }
    open.clear();
    found.clear();
    ownObject = UltraScriptValue();
}

// ----- before a run -----

bool UltraScriptApplications::CanReach() { return Transport() != nullptr; }

std::vector<std::string> UltraScriptApplications::NamedIn(const UltraScriptProgram& program) {
    std::vector<std::string> out;
    if (program.success && program.body) CollectNamed(*program.body, out);
    return out;
}

std::vector<std::string> UltraScriptApplications::NamedIn(const std::string& script) {
    if (script.find(kApplication) == std::string::npos) return {};
    return NamedIn(UltraScriptParser::Parse(script, UltraScriptParser::SyntaxOf(script)));
}

void UltraScriptApplications::Prepare(const std::vector<std::string>& wanted, IUltraScriptTransport::Progress progress, IUltraScriptTransport::Done done) {
    const auto transport = Transport();
    std::vector<std::string> others;
    if (transport) for (const auto& name : wanted) if (!transport->IsThisApplication(name)) others.push_back(name);
    // Without a transport the script itself says what is missing, where it is.
    if (others.empty()) { done(std::string()); return; }
    transport->Prepare(others, std::move(progress), std::move(done));
}

// ----- this application -----

void UltraScriptApplications::SetVisitor(UltraScriptVisitor visitor) { VisitorHeld() = std::move(visitor); }
const UltraScriptVisitor& UltraScriptApplications::Visitor() { return VisitorHeld(); }

void UltraScriptApplications::SetTransport(std::shared_ptr<IUltraScriptTransport> transport) {
    std::lock_guard<std::mutex> lock(TransportMutex());
    TransportHeld() = std::move(transport);
}

std::shared_ptr<IUltraScriptTransport> UltraScriptApplications::Transport() {
    std::lock_guard<std::mutex> lock(TransportMutex());
    return TransportHeld();
}

} // namespace UltraCanvas
