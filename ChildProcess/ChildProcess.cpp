#include <Windows.h>
#include <stdio.h>
#include <stdlib.h>

/// <summary>
/// Дочерний консольный процесс: получает через командную строку адрес области
/// собственной виртуальной памяти, ожидает готовности данных от родителя,
/// читает сообщение, записывает ответное сообщение по тому же адресу
/// и сигнализирует о готовности ответа.
/// </summary>
/// <param name="argc">Количество аргументов командной строки (должно быть 2).</param>
/// <param name="argv">argv[1] - адрес области виртуальной памяти (десятичное число).</param>
/// <returns>0 при успешном выполнении, 1 в случае ошибки.</returns>
int main(int argc, char* argv[])
{
	/// <summary>Включение UTF-8 для корректного вывода русских сообщений.</summary>
	SetConsoleOutputCP(CP_UTF8);

	/// <summary>Проверка параметров командной строки: должен быть передан адрес памяти.</summary>
	if (argc != 2)
	{
		fprintf(stderr, "[Дочерний] Ошибка: не задан адрес виртуальной памяти в командной строке.\n");
		return 1;
	}

	char* endPtr = NULL;
	unsigned long long address = strtoull(argv[1], &endPtr, 10);
	if (endPtr == argv[1] || *endPtr != '\0' || address == 0)
	{
		fprintf(stderr, "[Дочерний] Ошибка: некорректный адрес \"%s\".\n", argv[1]);
		return 1;
	}
	char* pMemory = (char*)address;
	printf("[Дочерний] Процесс запущен, PID = %lu, адрес памяти: %p.\n",
		GetCurrentProcessId(), pMemory);

	/// <summary>Открытие событий синхронизации, созданных родительским процессом.</summary>
	HANDLE hParentReady = OpenEventA(SYNCHRONIZE, FALSE, "ParentReadyEvent");
	HANDLE hChildReady = OpenEventA(EVENT_MODIFY_STATE, FALSE, "ChildReadyEvent");
	if (hParentReady == NULL || hChildReady == NULL)
	{
		fprintf(stderr, "[Дочерний] Ошибка открытия событий (код %lu).\n", GetLastError());
		return 1;
	}

	/// <summary>Ожидание сигнала родителя о том, что данные записаны в память.</summary>
	WaitForSingleObject(hParentReady, INFINITE);

	/// <summary>Чтение сообщения из собственной виртуальной памяти.</summary>
	printf("[Дочерний] Прочитано сообщение из памяти: %s\n", pMemory);

	/// <summary>Запись ответного сообщения по тому же адресу.</summary>
	const char* response = "Ответ дочернего процесса: сообщение успешно получено и обработано!";
	strcpy_s(pMemory, strlen(response) + 1, response);

	/// <summary>Сигнал родителю: ответ готов к чтению.</summary>
	SetEvent(hChildReady);
	printf("[Дочерний] Ответ записан, родитель уведомлен.\n");

	/// <summary>Освобождение дескрипторов событий.</summary>
	CloseHandle(hParentReady);
	CloseHandle(hChildReady);

	return 0;
}
