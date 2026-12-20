#include "alfred/server_security.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#define NOMINMAX
#include <windows.h>
#include <aclapi.h>

static void check(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}

// Check the inherited DACL with an Administrators-owned object and a token
// whose Administrators SID is disabled: the elevated -> normal transition.
static void check_access(const std::filesystem::path &path, HANDLE token, PSID administrators) {
    PACL acl = nullptr;
    PSECURITY_DESCRIPTOR allocated = nullptr;
    check(GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
        nullptr, nullptr, &acl, nullptr, &allocated) == ERROR_SUCCESS, "read inherited ACL");
    // Private data must not become readable by other local accounts.
    DWORD user_size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &user_size);
    std::vector<unsigned char> user(user_size);
    check(GetTokenInformation(token, TokenUser, user.data(), user_size, &user_size), "user SID");
    BYTE system[SECURITY_MAX_SID_SIZE];
    DWORD system_size = sizeof(system);
    check(CreateWellKnownSid(WinLocalSystemSid, nullptr, system, &system_size), "system SID");
    check(acl != nullptr, "missing private data ACL");
    bool private_grants = acl->AceCount == 2;
    for (DWORD i = 0; i < acl->AceCount; ++i) {
        void *entry = nullptr;
        check(GetAce(acl, i, &entry), "read ACE");
        const auto ace = static_cast<ACCESS_ALLOWED_ACE *>(entry);
        private_grants = private_grants && ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE &&
            (EqualSid(&ace->SidStart, system) ||
             EqualSid(&ace->SidStart, reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid));
    }
    SECURITY_DESCRIPTOR descriptor;
    InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorOwner(&descriptor, administrators, FALSE);
    SetSecurityDescriptorGroup(&descriptor, administrators, FALSE);
    SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE);
    GENERIC_MAPPING mapping{FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS};
    DWORD granted = 0, size = sizeof(PRIVILEGE_SET) + 4096;
    std::vector<unsigned char> privileges(size);
    BOOL allowed = FALSE;
    const bool checked = AccessCheck(&descriptor, token, FILE_ALL_ACCESS, &mapping,
        reinterpret_cast<PRIVILEGE_SET *>(privileges.data()), &size, &granted, &allowed);
    LocalFree(allocated);
    check(checked && allowed, "normal user cannot access Administrators-owned inherited data");
    check(private_grants, "private data must grant only concrete account SID and SYSTEM");
}

int main(int argc, char **argv) {
    HANDLE process = nullptr, restricted = nullptr, impersonation = nullptr;
    std::filesystem::path root;
    try {
        check(argc == 2, "test directory required");
        check(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &process), "process token");
        BYTE administrators[SECURITY_MAX_SID_SIZE];
        DWORD size = sizeof(administrators);
        check(CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, administrators, &size), "admin SID");
        SID_AND_ATTRIBUTES disabled{administrators, 0};
        check(CreateRestrictedToken(process, DISABLE_MAX_PRIVILEGE, 1, &disabled, 0, nullptr,
            0, nullptr, &restricted), "restricted token");
        check(DuplicateToken(restricted, SecurityImpersonation, &impersonation), "impersonation token");
        root = std::filesystem::absolute(argv[1]) / alfred::secure_random_hex(8);
        alfred::secure_data_directory(root);
        std::filesystem::create_directories(root / "models" / "download");
        const auto model = root / "models" / "download" / "fixture.gguf";
        { std::ofstream file(model); file << "public ACL fixture"; check(bool(file), "write fixture"); }
        const auto config = root / "server.json";
        { std::ofstream file(config); file << "{}"; check(bool(file), "write config"); }
        for (const auto &path : {root, root / "models", root / "models" / "download", model, config})
            check_access(path, impersonation, administrators);
        check(ImpersonateLoggedOnUser(impersonation), "use normal restricted token");
        {
            std::ifstream read_config(config);
            check(bool(read_config), "normal token cannot open configuration");
            std::filesystem::create_directories(root / "downloads" / "partial" / "new-download");
            const auto partial = root / "downloads" / "partial" / "new-download" / "fixture.gguf";
            { std::ofstream file(partial); file << "public downloaded fixture"; check(bool(file), "normal download write"); }
            std::filesystem::rename(partial.parent_path(), root / "models" / "new-download");
            std::ifstream read_model(root / "models" / "new-download" / "fixture.gguf");
            check(bool(read_model), "normal token cannot reopen published model");
        }
        check(RevertToSelf(), "restore process token");
        // A second initialization must preserve normal-token access as well.
        alfred::secure_data_directory(root);
        check_access(model, impersonation, administrators);
        std::filesystem::remove_all(root);
        CloseHandle(impersonation); CloseHandle(restricted); CloseHandle(process);
        std::cout << "PASS: inherited config/model ACL accepts normal user with administrator owner\n";
        return 0;
    } catch (const std::exception &error) {
        RevertToSelf();
        if (impersonation) CloseHandle(impersonation);
        if (restricted) CloseHandle(restricted);
        if (process) CloseHandle(process);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
