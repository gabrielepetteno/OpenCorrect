#include "update_task.h"

#include <windows.h>
#include <oleauto.h>
#include <taskschd.h>

namespace
{
    constexpr wchar_t kTaskName[] = L"Correttore Italiano Update";
    constexpr wchar_t kArguments[] = L"--install-update";
    // The local system account runs it; administrators and the system may
    // change it; every signed-in user may read and start it (FRFX), which
    // is all the tray needs.
    constexpr wchar_t kSystemAccount[] = L"S-1-5-18";
    constexpr wchar_t kTaskSecurity[] = L"D:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FRFX;;;AU)";

    template <typename T> struct Com
    {
        T *p = nullptr;
        ~Com() { if (p) p->Release(); }
        T **operator&() { return &p; }
        T *operator->() const { return p; }
        explicit operator bool() const { return p != nullptr; }
    };

    struct Bstr
    {
        BSTR value;
        explicit Bstr(const wchar_t *text) : value(SysAllocString(text)) {}
        ~Bstr() { SysFreeString(value); }
        operator BSTR() const { return value; }
    };

    VARIANT Text(BSTR text)
    {
        VARIANT v;
        VariantInit(&v);
        v.vt = VT_BSTR;
        v.bstrVal = text;
        return v;
    }

    VARIANT Empty()
    {
        VARIANT v;
        VariantInit(&v);
        return v;
    }

    // The task service and its root folder.
    bool OpenRoot(Com<ITaskService> &service, Com<ITaskFolder> &root)
    {
        if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService,
                reinterpret_cast<void **>(&service))))
        {
            return false;
        }
        if (FAILED(service->Connect(Empty(), Empty(), Empty(), Empty())))
            return false;
        Bstr path(L"\\");
        return SUCCEEDED(service->GetFolder(path, &root));
    }

    struct ComScope
    {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ~ComScope() { if (SUCCEEDED(hr)) CoUninitialize(); }
    };
}

bool UpdateTask::Register(const std::wstring &exePath)
{
    ComScope com;
    Com<ITaskService> service;
    Com<ITaskFolder> root;
    if (!OpenRoot(service, root))
        return false;
    Com<ITaskDefinition> task;
    if (FAILED(service->NewTask(0, &task)))
        return false;

    Com<IRegistrationInfo> info;
    if (SUCCEEDED(task->get_RegistrationInfo(&info)))
    {
        Bstr author(L"Correttore Italiano");
        Bstr description(L"Installs signed Correttore Italiano updates in the background.");
        info->put_Author(author);
        info->put_Description(description);
    }

    Com<IPrincipal> principal;
    if (FAILED(task->get_Principal(&principal)))
        return false;
    Bstr system(kSystemAccount);
    if (FAILED(principal->put_UserId(system)) || FAILED(principal->put_LogonType(TASK_LOGON_SERVICE_ACCOUNT)) ||
        FAILED(principal->put_RunLevel(TASK_RUNLEVEL_HIGHEST)))
    {
        return false;
    }

    Com<ITaskSettings> settings;
    if (FAILED(task->get_Settings(&settings)))
        return false;
    Bstr limit(L"PT30M");
    settings->put_DisallowStartIfOnBatteries(VARIANT_FALSE);
    settings->put_StopIfGoingOnBatteries(VARIANT_FALSE);
    settings->put_ExecutionTimeLimit(limit);
    // Two trays (two signed-in users) asking at once: one install.
    settings->put_MultipleInstances(TASK_INSTANCES_IGNORE_NEW);
    settings->put_AllowDemandStart(VARIANT_TRUE);
    settings->put_StartWhenAvailable(VARIANT_FALSE);

    Com<IActionCollection> actions;
    Com<IAction> action;
    Com<IExecAction> exec;
    if (FAILED(task->get_Actions(&actions)) || FAILED(actions->Create(TASK_ACTION_EXEC, &action)) ||
        FAILED(action->QueryInterface(IID_IExecAction, reinterpret_cast<void **>(&exec))))
    {
        return false;
    }
    std::wstring folder = exePath.substr(0, exePath.find_last_of(L'\\'));
    Bstr path(exePath.c_str());
    Bstr arguments(kArguments);
    Bstr workingDirectory(folder.c_str());
    if (FAILED(exec->put_Path(path)) || FAILED(exec->put_Arguments(arguments)) ||
        FAILED(exec->put_WorkingDirectory(workingDirectory)))
    {
        return false;
    }

    Bstr name(kTaskName);
    Bstr security(kTaskSecurity);
    Com<IRegisteredTask> registered;
    return SUCCEEDED(root->RegisterTaskDefinition(name, task.p, TASK_CREATE_OR_UPDATE, Text(system), Empty(),
        TASK_LOGON_SERVICE_ACCOUNT, Text(security), &registered));
}

bool UpdateTask::Unregister()
{
    ComScope com;
    Com<ITaskService> service;
    Com<ITaskFolder> root;
    if (!OpenRoot(service, root))
        return false;
    Bstr name(kTaskName);
    HRESULT hr = root->DeleteTask(name, 0);
    return SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

bool UpdateTask::Start()
{
    ComScope com;
    Com<ITaskService> service;
    Com<ITaskFolder> root;
    if (!OpenRoot(service, root))
        return false;
    Bstr name(kTaskName);
    Com<IRegisteredTask> task;
    if (FAILED(root->GetTask(name, &task)))
        return false;
    Com<IRunningTask> running;
    return SUCCEEDED(task->Run(Empty(), &running));
}

std::wstring UpdateTask::Describe()
{
    ComScope com;
    Com<ITaskService> service;
    Com<ITaskFolder> root;
    if (!OpenRoot(service, root))
        return L"task service unreachable";
    Bstr name(kTaskName);
    Com<IRegisteredTask> task;
    if (FAILED(root->GetTask(name, &task)))
        return L"no update task";
    Com<ITaskDefinition> definition;
    Com<IActionCollection> actions;
    Com<IAction> action;
    Com<IExecAction> exec;
    BSTR path = nullptr;
    if (FAILED(task->get_Definition(&definition)) || FAILED(definition->get_Actions(&actions)) ||
        FAILED(actions->get_Item(1, &action)) ||
        FAILED(action->QueryInterface(IID_IExecAction, reinterpret_cast<void **>(&exec))) ||
        FAILED(exec->get_Path(&path)))
    {
        return L"update task unreadable";
    }
    std::wstring result = L"update task: " + std::wstring(path ? path : L"");
    SysFreeString(path);
    return result;
}
