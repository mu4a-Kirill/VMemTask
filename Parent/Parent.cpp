#include <Windows.h>
#include <stdio.h>

/// <summary>Размер области виртуальной памяти, выделяемой в дочернем процессе.</summary>
#define BUFFER_SIZE 512

/// <summary>Фиксированный адрес выделяемой области в адресном пространстве дочернего процесса.</summary>
#define CHILD_MEMORY_ADDRESS ((LPVOID)0x0000000020000000ULL)

/// <summary>
/// Родительский процесс: создает дочерний консольный процесс, выделяет память
/// в его адресном пространстве (VirtualAllocEx), записывает в нее сообщение
/// (WriteProcessMemory) и читает ответ (ReadProcessMemory). Адрес области
/// передается дочернему процессу через командную строку.
/// </summary>
/// <returns>0 при успешном выполнении, 1 в случае ошибки.</returns>
int main()
{
	/// <summary>Включение UTF-8 для корректного вывода русских сообщений.</summary>
	SetConsoleOutputCP(CP_UTF8);

	/// <summary>Создание именованных событий синхронизации
	/// (события создаются до запуска дочернего процесса, чтобы он мог их открыть).</summary>
	HANDLE hParentReady = CreateEventA(NULL, FALSE, FALSE, "ParentReadyEvent");
	HANDLE hChildReady = CreateEventA(NULL, FALSE, FALSE, "ChildReadyEvent");
	if (hParentReady == NULL || hChildReady == NULL)
	{
		fprintf(stderr, "[Родитель] Ошибка создания событий (код %lu).\n", GetLastError());
		return 1;
	}

	/// <summary>Запуск дочернего консольного процесса; адрес памяти передается через командную строку.</summary>
	STARTUPINFOA si = { sizeof(si) };
	PROCESS_INFORMATION pi;
	char cmdLine[128];
	sprintf_s(cmdLine, "ChildProcess.exe %llu", (unsigned long long)CHILD_MEMORY_ADDRESS);

	if (!CreateProcessA(NULL, cmdLine, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
	{
		fprintf(stderr, "[Родитель] Ошибка запуска дочернего процесса (код %lu).\n", GetLastError());
		CloseHandle(hParentReady);
		CloseHandle(hChildReady);
		return 1;
	}
	printf("[Родитель] Дочерний процесс запущен, PID = %lu.\n", pi.dwProcessId);

	/// <summary>Выделение области виртуальной памяти в адресном пространстве дочернего процесса.</summary>
	LPVOID pChildMemory = VirtualAllocEx(pi.hProcess, CHILD_MEMORY_ADDRESS, BUFFER_SIZE,
		MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (pChildMemory == NULL)
	{
		fprintf(stderr, "[Родитель] Ошибка VirtualAllocEx (код %lu).\n", GetLastError());
		TerminateProcess(pi.hProcess, 1);
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);
		CloseHandle(hParentReady);
		CloseHandle(hChildReady);
		return 1;
	}
	printf("[Родитель] Память выделена в дочернем процессе по адресу: %p.\n", pChildMemory);

	/// <summary>Запись сообщения в память дочернего процесса.</summary>
	const char* message = "Привет от родительского процесса! Обработай это сообщение.";
	if (!WriteProcessMemory(pi.hProcess, pChildMemory, (LPVOID)message, strlen(message) + 1, NULL))
	{
		fprintf(stderr, "[Родитель] Ошибка WriteProcessMemory (код %lu).\n", GetLastError());
		TerminateProcess(pi.hProcess, 1);
		VirtualFreeEx(pi.hProcess, pChildMemory, 0, MEM_RELEASE);
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);
		CloseHandle(hParentReady);
		CloseHandle(hChildReady);
		return 1;
	}

	/// <summary>Сигнал дочернему процессу: данные записаны и доступны для чтения.</summary>
	SetEvent(hParentReady);
	printf("[Родитель] Сообщение отправлено, ожидание ответа...\n");

	/// <summary>Ожидание готовности ответа от дочернего процесса.</summary>
	WaitForSingleObject(hChildReady, INFINITE);

	/// <summary>Чтение ответа из памяти дочернего процесса.</summary>
	char buffer[BUFFER_SIZE] = { 0 };
	if (!ReadProcessMemory(pi.hProcess, pChildMemory, buffer, sizeof(buffer) - 1, NULL))
	{
		fprintf(stderr, "[Родитель] Ошибка ReadProcessMemory (код %lu).\n", GetLastError());
		TerminateProcess(pi.hProcess, 1);
		VirtualFreeEx(pi.hProcess, pChildMemory, 0, MEM_RELEASE);
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);
		CloseHandle(hParentReady);
		CloseHandle(hChildReady);
		return 1;
	}
	printf("[Родитель] Получен ответ из памяти дочернего процесса: %s\n", buffer);

	/// <summary>Освобождение виртуальной памяти в дочернем процессе.</summary>
	if (!VirtualFreeEx(pi.hProcess, pChildMemory, 0, MEM_RELEASE))
	{
		fprintf(stderr, "[Родитель] Ошибка VirtualFreeEx (код %lu).\n", GetLastError());
	}

	/// <summary>Ожидание завершения дочернего процесса и освобождение дескрипторов.</summary>
	WaitForSingleObject(pi.hProcess, INFINITE);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	CloseHandle(hParentReady);
	CloseHandle(hChildReady);

	printf("[Родитель] Работа завершена.\n");
	return 0;
}
