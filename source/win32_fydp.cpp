#include "fydp_platform.h"

#include <windows.h>
#include <stdio.h>
#include <malloc.h>
#include <xinput.h>
#include <dsound.h>

#include "win32_fydp.h"

global_variable bool GlobalRunning;
global_variable bool GlobalPause;
global_variable win32_offscreen_buffer GlobalBackbuffer;
global_variable LPDIRECTSOUNDBUFFER GlobalSecondaryBuffer;
global_variable int64 GlobalPerfCounterFrequency;
global_variable bool32 DEBUGGlobalShowCursor;
global_variable WINDOWPLACEMENT GlobalWindowPosition = { sizeof(GlobalWindowPosition) };

//https://devblogs.microsoft.com/oldnewthing/20100412-00/?p=14353
internal void 
ToggleFullscreen(HWND window)
{
	DWORD style = GetWindowLong(window, GWL_STYLE);
	if (style & WS_OVERLAPPEDWINDOW)
	{
		MONITORINFO monitorInfo = { sizeof(monitorInfo) };
		if (GetWindowPlacement(window, &GlobalWindowPosition) && GetMonitorInfo(MonitorFromWindow(window,MONITOR_DEFAULTTOPRIMARY), &monitorInfo))
		{
			SetWindowLong(window, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
			SetWindowPos(window, HWND_TOP,
				monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top,
				monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
				monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
				SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
		}
	}
	else {
		SetWindowLong(window, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
		SetWindowPlacement(window, &GlobalWindowPosition);
		SetWindowPos(window, 0, 0, 0, 0, 0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
			SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
	}
}

#define X_INPUT_GET_STATE(name) DWORD WINAPI name(DWORD dwUserIndex, XINPUT_STATE *pState)
typedef X_INPUT_GET_STATE(x_input_get_state);
X_INPUT_GET_STATE(XInputGetStateStub)
{
	return(ERROR_DEVICE_NOT_CONNECTED);
}
global_variable x_input_get_state* XInputGetState_ = XInputGetStateStub;
#define XInputGetState XInputGetState_

#define X_INPUT_SET_STATE(name) DWORD WINAPI name(DWORD dwUserIndex, XINPUT_VIBRATION *pVibration)
typedef X_INPUT_SET_STATE(x_input_set_state);
X_INPUT_SET_STATE(XInputSetStateStub)
{
	return(ERROR_DEVICE_NOT_CONNECTED);
}
global_variable x_input_set_state *XInputSetState_ = XInputSetStateStub;
#define XInputSetState XInputSetState_

#define DIRECT_SOUND_CREATE(name) HRESULT WINAPI name(LPCGUID pcGuidDevice, LPDIRECTSOUND *ppDS, LPUNKNOWN pUnkOuter)
typedef DIRECT_SOUND_CREATE(direct_sound_create);

DEBUG_PLATFORM_FREE_FILE_MEMORY(DEBUGPlatformFreeFileMemory)
{
	if (memory) {
		VirtualFree(memory, 0, MEM_RELEASE);
	}
}

DEBUG_PLATFORM_READ_ENTIRE_FILE(DEBUGPlatformReadEntireFile)
{
	debug_read_file_result result = {};
	HANDLE fileHandle = CreateFileA(filename, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
	if (fileHandle != INVALID_HANDLE_VALUE)
	{
		LARGE_INTEGER fileSize;
		if (GetFileSizeEx(fileHandle, &fileSize))
		{
			uint32 fileSize32 = SafeTruncateUInt64(fileSize.QuadPart);
			result.Contents = VirtualAlloc(0, fileSize32, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
			if (result.Contents)
			{
				DWORD bytesRead;
				if (ReadFile(fileHandle, result.Contents, fileSize32, &bytesRead, 0))
				{
					result.ContentsSize = fileSize32;
				}
				else
				{
					DEBUGPlatformFreeFileMemory(thread, result.Contents);
					result.Contents = 0;
				}
			}
		}
		CloseHandle(fileHandle);
	}
	return (result);
}

DEBUG_PLATFORM_WRITE_ENTIRE_FILE(DEBUGPlatformWriteEntireFile)
{
	bool32 result = false;
	HANDLE fileHandle = CreateFileA(filename, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	if (fileHandle != INVALID_HANDLE_VALUE)
	{
		DWORD bytesWritten;
		if (WriteFile(fileHandle, memory, memorySize, &bytesWritten, 0))
		{
			result = (bytesWritten == memorySize);
		}
		else
		{
		}
		CloseHandle(fileHandle);
	}
	return (result);
}
inline FILETIME
Win32GetLastWriteTime(char* filename)
{
	FILETIME lastWirteTime = {};

#if 0
	WIN32_FIND_DATA findData;
	HANDLE findHandle = FindFirstFileA(filename, &findData);
	if (findHandle != INVALID_HANDLE_VALUE)
	{
		lastWirteTime = findData.ftLastWriteTime;
		FindClose(findHandle);
	}
#else
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (GetFileAttributesEx(filename, GetFileExInfoStandard, &data))
	{
		lastWirteTime = data.ftLastWriteTime;
	}
#endif // 0

	
	return(lastWirteTime);
}

internal win32_game_code
Win32LoadGameCode(char* sourceDllName, char* tempDllName, char* lockFileName)
{
	win32_game_code result = {};

	WIN32_FILE_ATTRIBUTE_DATA ignored;
	if (!GetFileAttributesEx(lockFileName, GetFileExInfoStandard, &ignored))
	{
		result.DllLastWriteTime = Win32GetLastWriteTime(sourceDllName);

		CopyFile(sourceDllName, tempDllName, FALSE);
		result.GameCodeDll = LoadLibrary(tempDllName);
		if (result.GameCodeDll)
		{
			result.UpdateAndRender = (game_update_and_render*)GetProcAddress(result.GameCodeDll, "GameUpdateAndRender");
			result.GetSoundSamples = (game_get_sound_samples*)GetProcAddress(result.GameCodeDll, "GameGetSoundSamples");
			result.IsValid = (result.UpdateAndRender && result.GetSoundSamples);
		}
		if (!result.IsValid)
		{
			result.UpdateAndRender = GameUpdateAndRenderStub;
			result.GetSoundSamples = GameGetSoundSamplesStub;
		}
	}

	return (result);
}

internal void 
Win32UnloadGameCode(win32_game_code* gameCode)
{
	if (gameCode->GameCodeDll)
	{
		FreeLibrary(gameCode->GameCodeDll);
		gameCode->GameCodeDll = 0;
	}
	gameCode->IsValid = false;
	gameCode->UpdateAndRender = GameUpdateAndRenderStub;
	gameCode->GetSoundSamples = GameGetSoundSamplesStub;
}

internal void
Win32LoadXInput() 
{
	HMODULE xInputLibrary = LoadLibrary("xinput1_4.dll");
	if (!xInputLibrary)
	{
		xInputLibrary = LoadLibrary("xinput1_3.dll");
	}
	if (xInputLibrary)
	{
		XInputGetState = (x_input_get_state *)GetProcAddress(xInputLibrary, "XInputGetState");
		XInputSetState = (x_input_set_state *)GetProcAddress(xInputLibrary, "XInputSetState");
	}
}

internal void
Win32InitDSound(HWND window, int32 samplesPerSecond, int32 bufferSize)
{
	HMODULE dSoundLibrary = LoadLibrary("dsound.dll");
	if (dSoundLibrary)
	{
		direct_sound_create *directSoundCreate = (direct_sound_create *)GetProcAddress(dSoundLibrary, "DirectSoundCreate");
		LPDIRECTSOUND directSound;
		if (directSoundCreate && SUCCEEDED(directSoundCreate(0, &directSound, 0)))
		{
			WAVEFORMATEX waveFormat = {};
			waveFormat.wFormatTag = WAVE_FORMAT_PCM;
			waveFormat.nChannels = 2;
			waveFormat.nSamplesPerSec = samplesPerSecond;
			waveFormat.wBitsPerSample = 16;
			waveFormat.nBlockAlign = (waveFormat.nChannels * waveFormat.wBitsPerSample) / 8;
			waveFormat.nAvgBytesPerSec = waveFormat.nSamplesPerSec * waveFormat.nBlockAlign;
			waveFormat.cbSize = 0;

			if (SUCCEEDED(directSound->SetCooperativeLevel(window, DSSCL_PRIORITY)))
			{
				DSBUFFERDESC bufferDescription = { };
				bufferDescription.dwSize = sizeof(bufferDescription);
				bufferDescription.dwFlags = DSBCAPS_PRIMARYBUFFER;

				LPDIRECTSOUNDBUFFER primaryBuffer;
				if (SUCCEEDED(directSound->CreateSoundBuffer(&bufferDescription, &primaryBuffer, 0)))
				{
					HRESULT error = primaryBuffer->SetFormat(&waveFormat);
					if (SUCCEEDED(error))
					{

					}
					else
					{
						// logging
					}
				}
				else
				{
					// logging
				}
			}
			else
			{
				// logging
			}

			DSBUFFERDESC bufferDescription = { };
			bufferDescription.dwSize = sizeof(bufferDescription);
			bufferDescription.dwFlags = DSBCAPS_GETCURRENTPOSITION2;
			bufferDescription.dwBufferBytes = bufferSize;
			bufferDescription.lpwfxFormat = &waveFormat;

			HRESULT error = directSound->CreateSoundBuffer(&bufferDescription, &GlobalSecondaryBuffer, 0);
			if (SUCCEEDED(error))
			{

			}

		}
		else
		{
			//logging
		}
	}
}

internal win32_window_dimension
GetWindowDimension(HWND window)
{
	win32_window_dimension result;
	RECT clientRect;
	GetClientRect(window, &clientRect);
	result.Width = clientRect.right - clientRect.left;
	result.Height = clientRect.bottom - clientRect.top;
	return(result);
}

internal void
Win32ResizeDIBSection(win32_offscreen_buffer *buffer, int width, int height)
{
	if (buffer->Memory)
	{
		VirtualFree(buffer->Memory, 0, MEM_RELEASE);
	}
	buffer->Width = width;
	buffer->Height = height;
	buffer->BytesPerPixel = 4;
	buffer->Info.bmiHeader.biSize = sizeof(buffer->Info.bmiHeader);
	buffer->Info.bmiHeader.biWidth = buffer->Width;
	buffer->Info.bmiHeader.biHeight = -buffer->Height;
	buffer->Info.bmiHeader.biPlanes = 1;
	buffer->Info.bmiHeader.biBitCount = 32;
	buffer->Info.bmiHeader.biCompression = BI_RGB;

	int bitmapMemorySize = (buffer->Width * buffer->Height) * buffer->BytesPerPixel;
	buffer->Memory = VirtualAlloc(0, bitmapMemorySize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	buffer->Pitch = buffer->Width * buffer->BytesPerPixel;
}

internal void
Win32DisplayBufferInWindow(HDC deviceContext, int windowWidth, int windowHeight,
						   win32_offscreen_buffer *buffer,
						   int x, int y, int width, int height)
{
	if ((windowWidth >= buffer->Width * 2) && (windowHeight >= buffer->Height * 2))
	{
		StretchDIBits(deviceContext,
			0, 0, 2 * buffer->Width, 2 * buffer->Height,
			0, 0, buffer->Width, buffer->Height,
			buffer->Memory,
			&buffer->Info,
			DIB_RGB_COLORS, SRCCOPY);
	}
	else
	{
		int offsetX = 10;
		int offsetY = 10;

		PatBlt(deviceContext, 0, 0, windowWidth, offsetY, BLACKNESS);
		PatBlt(deviceContext, 0, offsetY + buffer->Height, windowWidth, windowHeight, BLACKNESS);
		PatBlt(deviceContext, 0, 0, offsetX, windowHeight, BLACKNESS);
		PatBlt(deviceContext, offsetX + buffer->Width, 0, windowWidth, windowHeight, BLACKNESS);
		StretchDIBits(deviceContext,
			offsetX, offsetY, buffer->Width, buffer->Height,
			0, 0, buffer->Width, buffer->Height,
			buffer->Memory,
			&buffer->Info,
			DIB_RGB_COLORS, SRCCOPY);
	}
}

LRESULT 
Win32MainWinowCallback(HWND window,
				  UINT message,
				  WPARAM wParam,
				  LPARAM lParam)
{
	LRESULT result = 0;
	switch (message)
	{
		case WM_SYSKEYDOWN:
		case WM_SYSKEYUP:
		case WM_KEYDOWN:
		case WM_KEYUP:
		{
			WORD  vkCode = LOWORD(wParam);
			WORD keyFlags = HIWORD(lParam);
			bool wasDown = (keyFlags & KF_REPEAT) == KF_REPEAT;
			bool isDown = (keyFlags & KF_UP) != KF_UP;

			if (wasDown != isDown)
			{
				if (vkCode == 'W')
				{
					if (isDown)
					{
						OutputDebugString("W");
					}
				}
				else if (vkCode == 'A')
				{
				}
				else if (vkCode == 'S')
				{
				}
				else if (vkCode == 'D')
				{
				}
				else if (vkCode == 'Q')
				{
				}
				else if (vkCode == 'E')
				{
				}
				else if (vkCode == VK_UP)
				{
				}
				else if (vkCode == VK_LEFT)
				{
				}
				else if (vkCode == VK_DOWN)
				{
				}
				else if (vkCode == VK_RIGHT)
				{
				}
				else if (vkCode == VK_ESCAPE)
				{
					GlobalRunning = false;
				}
				else if (vkCode == VK_SPACE)
				{
				}
			}

			bool32 AltKeyWasDown = ((lParam & (1 << 29)));
			if (vkCode == VK_F4 && AltKeyWasDown) 
			{
				GlobalRunning = false;
			}
		} break;
		case WM_SIZE:
		{
		} break;
		case WM_ACTIVATEAPP:
			break;
		case WM_CLOSE:
			{
			GlobalRunning = false;
			PostQuitMessage(0);
			} break;
		case WM_SETCURSOR:
			{
				if (DEBUGGlobalShowCursor)
				{
					result = DefWindowProc(window, message, wParam, lParam);
				}
				else
				{
					SetCursor(0);
				}
			} break;
		case WM_DESTROY:
			GlobalRunning = false;
			break;
		case WM_PAINT: 
		{

			PAINTSTRUCT paint;
			HDC deviceContext = BeginPaint(window, &paint);
			int x = paint.rcPaint.left;
			int y = paint.rcPaint.top;
			int width = paint.rcPaint.right - paint.rcPaint.left;
			int height = paint.rcPaint.bottom - paint.rcPaint.top;

			win32_window_dimension dimension = GetWindowDimension(window);
			Win32DisplayBufferInWindow(deviceContext, dimension.Width, dimension.Height, &GlobalBackbuffer, x, y, width, height);
			EndPaint(window, &paint);
		} break;
		default:
		{
			result = DefWindowProc(window, message, wParam, lParam);
		} break;
	}
	return(result);
}

internal void
Win32ClearBuffer(win32_sound_output* soundOutput)
{
	VOID* region1;
	DWORD region1Size;
	VOID* region2;
	DWORD region2Size;


	if (SUCCEEDED(GlobalSecondaryBuffer->Lock(0, soundOutput->SecondaryBufferSize,
		&region1, &region1Size,
		&region2, &region2Size, 0)))
	{
		uint8* destSample = (uint8*)region1;
		for (DWORD byteIndex = 0; byteIndex < region1Size; ++byteIndex)
		{
			*destSample++ = 0;
		}
		destSample = (uint8*)region2;
		for (DWORD byteIndex = 0; byteIndex < region2Size; ++byteIndex)
		{
			*destSample++ = 0;
		}
	}
	GlobalSecondaryBuffer->Unlock(region1, region1Size, region2, region2Size);
}


internal void 
Win32FillSoundBuffer(win32_sound_output *soundOutput, DWORD byteToLock, DWORD bytesToWrite, game_sound_output_buffer* sourceBuffer)
{
	VOID* region1;
	DWORD region1Size;
	VOID* region2;
	DWORD region2Size;


	if (SUCCEEDED(GlobalSecondaryBuffer->Lock(byteToLock, bytesToWrite,
		&region1, &region1Size,
		&region2, &region2Size, 0)))
	{
		DWORD region1SampleCount = region1Size / soundOutput->BytesPerSample;
		int16* destSample = (int16*)region1;
		int16* sourceSample = sourceBuffer->Samples;
		for (DWORD sampleIndex = 0; sampleIndex < region1SampleCount; ++sampleIndex)
		{
			*destSample++ = *sourceSample++;
			*destSample++ = *sourceSample++;
			++soundOutput->RunningSampleIndex;
		}
		DWORD region2SampleCount = region2Size / soundOutput->BytesPerSample;
		destSample = (int16*)region2;
		for (DWORD sampleIndex = 0; sampleIndex < region2SampleCount; ++sampleIndex)
		{
			*destSample++ = *sourceSample++;
			*destSample++ = *sourceSample++;
			++soundOutput->RunningSampleIndex;
		}

		GlobalSecondaryBuffer->Unlock(region1, region1Size, region2, region2Size);
	}
}

internal void
Win32ProcessKeyboardMessage(game_button_state* newState, bool32 isDown)
{
	if (newState->EndedDown != isDown)
	{
		newState->EndedDown = isDown;
		++newState->HalfTransitionCount;
	}
}

internal void
Win32ProcessXInputDigitalButton(DWORD xInputButtonState, game_button_state* oldState, DWORD buttonBit, game_button_state* newState)
{
	newState->EndedDown = (xInputButtonState & buttonBit) == buttonBit;
	newState->HalfTransitionCount = (oldState->EndedDown != newState->EndedDown) ? 1 : 0;
}

internal real32
Win32ProcessXInputStickValue(SHORT value, SHORT deadZoneThreshold) 
{
	real32 result = 0;

	if (value < -deadZoneThreshold)
	{
		result = (real32)value / 32768.0f;
	}
	else if (value > deadZoneThreshold)
	{
		result = (real32)value / 32767.0f;
	}
	return(result);
}


internal void
CatStrings(size_t sourceACount, char* sourceA,
	size_t sourceBCount, char* sourceB,
	size_t DestCount, char* dest)
{
	for (int index = 0; index < sourceACount; ++index)
	{
		*dest++ = *sourceA++;
	}
	for (int index = 0; index < sourceBCount; ++index)
	{
		*dest++ = *sourceB++;
	}
	*dest++ = 0;
}


internal int
StringLength(char* string)
{
	int count = 0;
	while (*string++)
	{
		++count;
	}
	return(count);
}

internal void
Win32BuildExePathFileName(win32_state* state, char* fileName, int destCount, char* dest)
{
	CatStrings(state->OnePastLastExeFileNameSlash - state->ExeFileName, state->ExeFileName, StringLength(fileName), fileName, destCount, dest);
}

internal void
Win32GetInputFileLocation(win32_state* win32State, int slotIndex, int destCount, char* dest)
{
	Assert(slotIndex == 1);
	Win32BuildExePathFileName(win32State, "loop_edit.fydpi", destCount, dest);
}

internal win32_replay_buffer*
Win32GetReplayBuffer(win32_state* state, int unsigned index)
{
	Assert(index < ArrayCount(state->ReplayBuffers));
	win32_replay_buffer* result = &state->ReplayBuffers[index];
	return(result);
}

internal void
Win32BeginRecordingInput(win32_state* win32State, int inputRecordingIndex)
{
	win32_replay_buffer* replayBuffer = Win32GetReplayBuffer(win32State, inputRecordingIndex);
	if (replayBuffer->MemoryBlock)
	{
		win32State->InputRecordingIndex = inputRecordingIndex;

		char fileName[WIN32_STATE_FILE_NAME_COUNT];
		Win32GetInputFileLocation(win32State, inputRecordingIndex, sizeof(fileName), fileName);

		win32State->RecordingHandle = CreateFileA(fileName, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

		/*DWORD bytesToWrite = (uint32)(win32State->TotalSize);
		Assert(win32State->TotalSize == bytesToWrite);
		DWORD bytesWritten = 0;
		WriteFile(win32State->RecordingHandle, win32State->GameMemoryBlock, bytesToWrite, &bytesWritten, 0);*/

#if 0
		LARGE_INTEGER filePosition;
		filePosition.QuadPart = win32State->TotalSize;
		SetFilePointerEx(win32State->RecordingHandle, filePosition, 0, FILE_BEGIN);
#endif // 0

		CopyMemory(replayBuffer->MemoryBlock, win32State->GameMemoryBlock, win32State->TotalSize);
	}
}

internal void
Win32EndRecordingInput(win32_state* win32State)
{
	CloseHandle(win32State->RecordingHandle);
	win32State->InputRecordingIndex = 0;
}

internal void
Win32BeginInputPlayBack(win32_state* win32State, int inputPlayingIndex)
{
	win32_replay_buffer* replayBuffer = Win32GetReplayBuffer(win32State, inputPlayingIndex);
	if (replayBuffer->MemoryBlock)
	{
		win32State->InputPlayingIndex = inputPlayingIndex;
		char fileName[WIN32_STATE_FILE_NAME_COUNT];
		Win32GetInputFileLocation(win32State, inputPlayingIndex, sizeof(fileName), fileName);
		win32State->PlaybackHandle = CreateFileA(fileName, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);


		/*DWORD bytesToRead = (DWORD)win32State->TotalSize;
		Assert(win32State->TotalSize == bytesToRead);
		DWORD bytesRead;
		ReadFile(win32State->PlaybackHandle, win32State->GameMemoryBlock, bytesToRead, &bytesRead, 0);*/
#if 0
		LARGE_INTEGER filePosition;
		filePosition.QuadPart = win32State->TotalSize;
		SetFilePointerEx(win32State->PlaybackHandle, filePosition, 0, FILE_BEGIN);
#endif // 0

		CopyMemory(win32State->GameMemoryBlock, replayBuffer->MemoryBlock, win32State->TotalSize);
	}
}

internal void
Win32EndInputPlayBack(win32_state* win32State)
{
	CloseHandle(win32State->PlaybackHandle);
	win32State->InputPlayingIndex = 0;
}


internal void
Win32RecordInput(win32_state* win32State, game_input* newInput)
{
	DWORD bytesWritten = 0;
	WriteFile(win32State->RecordingHandle, newInput, sizeof(*newInput), &bytesWritten, 0);
}

internal void
Win32PlayBackInput(win32_state* win32State, game_input* newInput)
{
	DWORD bytesRead;
	if (ReadFile(win32State->PlaybackHandle, newInput, sizeof(*newInput), &bytesRead, 0))
	{
		if (bytesRead == 0)
		{
			int playingIndex = win32State->InputPlayingIndex;
			Win32EndInputPlayBack(win32State);
			Win32BeginInputPlayBack(win32State, playingIndex);
		}
	}
}

internal void
Win32ProcessPendingMessages(win32_state* win32State, game_controller_input* keyboardController)
{
	MSG message;
	while (PeekMessage(&message, 0, 0, 0, PM_REMOVE))
	{
		switch (message.message)
		{
			case WM_QUIT:
			{
				GlobalRunning = false;
			} break;
			case WM_SYSKEYDOWN:
			case WM_SYSKEYUP:
			case WM_KEYDOWN:
			case WM_KEYUP:
			{
				WORD  vkCode = LOWORD(message.wParam);
				WORD keyFlags = HIWORD(message.lParam);
				bool wasDown = (keyFlags & KF_REPEAT) == KF_REPEAT;
				bool isDown = (keyFlags & KF_UP) != KF_UP;

				if (wasDown != isDown)
				{
					if (vkCode == 'W')
					{
						Win32ProcessKeyboardMessage(&keyboardController->MoveUp, isDown);
					}
					else if (vkCode == 'A')
					{
						Win32ProcessKeyboardMessage(&keyboardController->MoveLeft, isDown);
					}
					else if (vkCode == 'S')
					{
						Win32ProcessKeyboardMessage(&keyboardController->MoveDown, isDown);
					}
					else if (vkCode == 'D')
					{
						Win32ProcessKeyboardMessage(&keyboardController->MoveRight, isDown);
					}
					else if (vkCode == 'Q')
					{
						Win32ProcessKeyboardMessage(&keyboardController->LeftShoulder, isDown);
					}
					else if (vkCode == 'E')
					{
						Win32ProcessKeyboardMessage(&keyboardController->RightShoulder, isDown);
					}
					else if (vkCode == VK_UP)
					{
						Win32ProcessKeyboardMessage(&keyboardController->ActionUp, isDown);
					}
					else if (vkCode == VK_LEFT)
					{
						Win32ProcessKeyboardMessage(&keyboardController->ActionLeft, isDown);
					}
					else if (vkCode == VK_DOWN)
					{
						Win32ProcessKeyboardMessage(&keyboardController->ActionDown, isDown);
					}
					else if (vkCode == VK_RIGHT)
					{
						Win32ProcessKeyboardMessage(&keyboardController->ActionRight, isDown);
					}
					else if (vkCode == VK_ESCAPE)
					{
						Win32ProcessKeyboardMessage(&keyboardController->Back, isDown);
					}
					else if (vkCode == VK_SPACE)
					{
						Win32ProcessKeyboardMessage(&keyboardController->Start, isDown);
					}
					else if (vkCode == 'P')
					{
						if (isDown)
						{
							GlobalPause = !GlobalPause;
						}
					}
					else if (vkCode == 'L')
					{
						if (isDown)
						{
							if (win32State->InputRecordingIndex == 0)
							{
								Win32BeginRecordingInput(win32State, 1);
							}
							else
							{
								Win32EndRecordingInput(win32State);
								Win32BeginInputPlayBack(win32State, 1);
							}
						}
					}

					bool32 AltKeyWasDown = ((message.lParam & (1 << 29)));
					if (vkCode == VK_F4 && AltKeyWasDown)
					{
						GlobalRunning = false;
					}
					if (isDown && vkCode == VK_RETURN && AltKeyWasDown)
					{
						if (message.hwnd)
						{
							ToggleFullscreen(message.hwnd);
						}
					}
				}
			} break;
			default:
			{
				TranslateMessage(&message);
				DispatchMessageA(&message);
			} break;
		}
	}
}


inline LARGE_INTEGER
Win32GetWallClock()
{
	LARGE_INTEGER result;
	QueryPerformanceCounter(&result);
	return(result);
}

inline real32
Win32GetSecondsElapsed(LARGE_INTEGER start, LARGE_INTEGER end) 
{
	real32 result = ((real32)(end.QuadPart - start.QuadPart) / (real32)GlobalPerfCounterFrequency);
	return(result);
}

internal void
Win32DebugDrawVertical(win32_offscreen_buffer* backbuffer, int x, int top, int bottom, uint32 color)
{
	if (top <= 0)
	{
		top = 0;
	}

	if (bottom >= backbuffer->Height)
	{
		bottom = backbuffer->Height;
	}
	if ((x >= 0) && (x < backbuffer->Width))
	{
		uint8* pixel = ((uint8*)backbuffer->Memory + x * (backbuffer->BytesPerPixel) + top * backbuffer->Pitch);
		for (int y = top; y < bottom; ++y)
		{
			*(uint32*)pixel = color;
			pixel += backbuffer->Pitch;
		}
	}
}

inline void
Win32DrawSoundBufferMarker(win32_offscreen_buffer* backbuffer, win32_sound_output* soundOutput, real32 c, int padX, int top, int bottom, DWORD value, uint32 color)
{
	Assert(value < soundOutput->SecondaryBufferSize);
	real32 xreal32 = (c * (real32)value);
	int x = padX + (int)xreal32;
	Win32DebugDrawVertical(backbuffer, x, top, bottom, color);
}

internal void
Win32DebugSyncDisplay(win32_offscreen_buffer* backbuffer, int markerCount, win32_debug_time_marker* markers, win32_sound_output* soundOutput, real32 targetSecondPerFrame)
{
	int padX = 16;
	int padY = 16;
	int top = padY;
	int bottom = backbuffer->Height - padY;

	real32 c = ((real32)backbuffer->Width - 2 * padX)/ (real32)soundOutput->SecondaryBufferSize;
	for (int markerIndex = 0; markerIndex < markerCount; ++markerIndex)
	{
		win32_debug_time_marker* thisMarker = &markers[markerIndex];
		Win32DrawSoundBufferMarker(backbuffer, soundOutput, c, padX, top, bottom, thisMarker->PlayCursor, 0xFFFFFFFF);
		Win32DrawSoundBufferMarker(backbuffer, soundOutput, c, padX, top, bottom, thisMarker->WriteCursor, 0x000000FF);
	}
}
internal void
Win32GetExeFileName(win32_state* state)
{
	DWORD sizeOfFileName = GetModuleFileNameA(0, state->ExeFileName, sizeof(state->ExeFileName));
	state->OnePastLastExeFileNameSlash = state->ExeFileName;
	for (char* scan = state->ExeFileName; *scan; ++scan)
	{
		if (*scan == '\\') {
			state->OnePastLastExeFileNameSlash = scan + 1;
		}
	}
}

int WINAPI  
WinMain(HINSTANCE hInstance,
	    HINSTANCE hPrevInstance,
	    LPSTR lpCmdLine,
	    int nShowCmd)
{

	win32_state win32State = {};
	Win32GetExeFileName(&win32State);
	char sourceGameCodeDllFullPath[WIN32_STATE_FILE_NAME_COUNT];
	Win32BuildExePathFileName(&win32State, "fydp.dll", sizeof(sourceGameCodeDllFullPath), sourceGameCodeDllFullPath);
	char tempGameCodeDllFullPath[WIN32_STATE_FILE_NAME_COUNT];
	Win32BuildExePathFileName(&win32State, "fydp_temp.dll", sizeof(tempGameCodeDllFullPath), tempGameCodeDllFullPath);
	char lockFullPath[WIN32_STATE_FILE_NAME_COUNT];
	Win32BuildExePathFileName(&win32State, "lock.tmp", sizeof(lockFullPath), lockFullPath);

	LARGE_INTEGER perfCounterFrequencyResult;
	QueryPerformanceFrequency(&perfCounterFrequencyResult);
	GlobalPerfCounterFrequency = perfCounterFrequencyResult.QuadPart;

	UINT desiredSchedulerMS = 1;
	bool32 sleepIsGranular = timeBeginPeriod(desiredSchedulerMS) == TIMERR_NOERROR;

	Win32LoadXInput();


#if PROJECT_INTERNAL
	DEBUGGlobalShowCursor = true;
#endif // PROJECT_INTERNAL

	WNDCLASS windowClass = {};

	Win32ResizeDIBSection(&GlobalBackbuffer, 1280, 720);

	windowClass.style = CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = Win32MainWinowCallback;
	windowClass.hInstance = hInstance;
	windowClass.hCursor = LoadCursor(0, IDC_CROSS);
	windowClass.lpszClassName = "FollowYoerDreamProjectWindowClass";


	if (RegisterClass(&windowClass))
	{
		HWND windowHandle = CreateWindowEx(
			0,
			windowClass.lpszClassName,
			"Follow your dream",
			WS_OVERLAPPEDWINDOW|WS_VISIBLE,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			0,
			0,
			hInstance,
			0
		);
		if (windowHandle) {

			HDC deviceContext = GetDC(windowHandle);
			
			int monitorRefreshHz = 60;
			/*int win32RefreshRate = GetDeviceCaps(deviceContext, VREFRESH);
			if (win32RefreshRate > 1)
			{
				monitorRefreshHz = win32RefreshRate;
			}*/

			real32 gameUpdateHz = (monitorRefreshHz / 2.0f);

			real32 targetSecondsPerFrame = 1.0f / (real32)gameUpdateHz;
			win32_sound_output soundOutput = {};
			soundOutput.SamplesPerSecond = 48000;
			soundOutput.BytesPerSample = sizeof(int16) * 2;
			soundOutput.SecondaryBufferSize = soundOutput.SamplesPerSecond * soundOutput.BytesPerSample;
			soundOutput.SafetyBytes = (int)(((real32)soundOutput.SamplesPerSecond * (real32)soundOutput.BytesPerSample / gameUpdateHz) / 3.0f);
			Win32InitDSound(windowHandle, soundOutput.SamplesPerSecond, soundOutput.SecondaryBufferSize);
			Win32ClearBuffer(&soundOutput);
			GlobalSecondaryBuffer->Play(0, 0, DSBPLAY_LOOPING);

			int16* samples = (int16*) VirtualAlloc(0, soundOutput.SecondaryBufferSize, MEM_COMMIT| MEM_RESERVE, PAGE_READWRITE);

#if PROJECT_INTERNAL
			LPVOID baseAddress = (LPVOID)Terabytes((uint64)2);
#else
			LPVOID baseAddress = 0;
#endif 

			game_memory gameMemory = {};
			gameMemory.PermanentStorageSize = Megabytes(64);
			gameMemory.TransientStorageSize = Gigabytes((uint64)3);

			gameMemory.DEBUGPlatformFreeFileMemory = DEBUGPlatformFreeFileMemory;
			gameMemory.DEBUGPlatformReadEntireFile = DEBUGPlatformReadEntireFile;
			gameMemory.DEBUGPlatformWriteEntireFile = DEBUGPlatformWriteEntireFile;

			win32State.TotalSize = gameMemory.PermanentStorageSize + gameMemory.TransientStorageSize;
			win32State.GameMemoryBlock = VirtualAlloc(baseAddress, (size_t)win32State.TotalSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
			gameMemory.PermanentStorage = win32State.GameMemoryBlock;
			gameMemory.TransientStorage = ((uint8*)gameMemory.PermanentStorage + gameMemory.PermanentStorageSize);

			for (int replayIndex = 0; replayIndex < ArrayCount(win32State.ReplayBuffers); ++replayIndex)
			{
				win32_replay_buffer* replayBuffer = &win32State.ReplayBuffers[replayIndex]; 
				replayBuffer->MemoryBlock = VirtualAlloc(0, (size_t)win32State.TotalSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

				if (!replayBuffer->MemoryBlock)
				{
						//diagnostic
				}
			}

			if (samples && gameMemory.PermanentStorage && gameMemory.TransientStorage)
			{
				game_input input[2] = {};
				game_input* newInput = &input[0];
				game_input* oldInput = &input[1];
				LARGE_INTEGER lastCounter = Win32GetWallClock();
				LARGE_INTEGER flipWallClock = Win32GetWallClock();

				int debugTimeMarkerIndex = 0;
				win32_debug_time_marker debugTimeMarkers[30] = {0};

				DWORD lastPlayCursor = 0;
				DWORD lastWriteCursor = 0;
				bool32 soundIsValid = false;
				DWORD audioLatencyBytes = 0;
				real32 audioLatencySeconds = 0;


				win32_window_dimension dimension1 = GetWindowDimension(windowHandle);
				PatBlt(deviceContext, 0, 0, dimension1.Width, dimension1.Width, BLACKNESS);

				win32_game_code game = Win32LoadGameCode(sourceGameCodeDllFullPath, tempGameCodeDllFullPath, lockFullPath);
				GlobalRunning = true;
				while (GlobalRunning)
				{
					newInput->dtForFrame = targetSecondsPerFrame;
					FILETIME newDllWriteTime = Win32GetLastWriteTime(sourceGameCodeDllFullPath);
					if (CompareFileTime(&newDllWriteTime, &game.DllLastWriteTime))
					{
						Win32UnloadGameCode(&game);
						game = Win32LoadGameCode(sourceGameCodeDllFullPath, tempGameCodeDllFullPath, lockFullPath);
					}

					game_controller_input* oldKeyboardController = GetController(oldInput, 0);
					game_controller_input* newKeyboardController = GetController(newInput, 0);
					game_controller_input zeroController = {};
					*newKeyboardController = zeroController;
					for (int buttonIndex = 0; buttonIndex < ArrayCount(newKeyboardController->Buttons); ++buttonIndex)
					{
						newKeyboardController->Buttons[buttonIndex].EndedDown = oldKeyboardController->Buttons[buttonIndex].EndedDown;
					}
					newKeyboardController->IsConnected = true;

					Win32ProcessPendingMessages(&win32State, newKeyboardController);

					if (!GlobalPause)
					{
						POINT mouseP;
						GetCursorPos(&mouseP);
						ScreenToClient(windowHandle, &mouseP);
						newInput->MouseX = mouseP.x;
						newInput->MouseY = mouseP.y;
						newInput->MouseZ = 0;

						Win32ProcessKeyboardMessage(&newInput->MouseButtons[0], GetKeyState(VK_LBUTTON) & (1 << 15));
						Win32ProcessKeyboardMessage(&newInput->MouseButtons[1], GetKeyState(VK_MBUTTON) & (1 << 15));
						Win32ProcessKeyboardMessage(&newInput->MouseButtons[2], GetKeyState(VK_RBUTTON) & (1 << 15));
						Win32ProcessKeyboardMessage(&newInput->MouseButtons[3], GetKeyState(VK_XBUTTON1) & (1 << 15));
						Win32ProcessKeyboardMessage(&newInput->MouseButtons[4], GetKeyState(VK_XBUTTON2) & (1 << 15));
						int maxControllerCount = XUSER_MAX_COUNT;
						if (maxControllerCount > (ArrayCount(newInput->Controllers) - 1))
						{
							maxControllerCount = ArrayCount(newInput->Controllers) - 1;
						}

						for (DWORD controllerIndex = 0; controllerIndex < XUSER_MAX_COUNT; ++controllerIndex)
						{
							DWORD ourControllerIndex = controllerIndex + 1;
							game_controller_input* oldController = GetController(oldInput, ourControllerIndex);
							game_controller_input* newController = GetController(newInput, ourControllerIndex);

							XINPUT_STATE controllerState;

							// Simply get the state of the controller from XInput.
							if (XInputGetState(controllerIndex, &controllerState) == ERROR_SUCCESS)
							{
								newController->IsConnected = true;
								XINPUT_GAMEPAD* pad = &controllerState.Gamepad;
								newController->IsAnalog = oldController->IsAnalog;
								newController->StickAverageX = Win32ProcessXInputStickValue(pad->sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
								newController->StickAverageY = Win32ProcessXInputStickValue(pad->sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);

								if ((newController->StickAverageX != 0.0f) || (newController->StickAverageY != 0.0f))
								{
									newController->IsAnalog = true;
								}

								if (pad->wButtons & XINPUT_GAMEPAD_DPAD_UP)
								{
									newController->StickAverageY = 1.0f;
									newController->IsAnalog = false;
								}
								if (pad->wButtons & XINPUT_GAMEPAD_DPAD_DOWN)
								{
									newController->StickAverageY = -1.0f;
									newController->IsAnalog = false;
								}
								if (pad->wButtons & XINPUT_GAMEPAD_DPAD_LEFT)
								{
									newController->StickAverageX = -1.0f;
									newController->IsAnalog = false;
								}
								if (pad->wButtons & XINPUT_GAMEPAD_DPAD_RIGHT)
								{
									newController->StickAverageX = 1.0f;
									newController->IsAnalog = false;
								}

								real32 threshold = 0.5f;
								Win32ProcessXInputDigitalButton((newController->StickAverageX < -threshold) ? 1 : 0, &oldController->MoveLeft, 1, &newController->MoveLeft);
								Win32ProcessXInputDigitalButton((newController->StickAverageX > threshold) ? 1 : 0, &oldController->MoveRight, 1, &newController->MoveRight);
								Win32ProcessXInputDigitalButton((newController->StickAverageY > threshold) ? 1 : 0, &oldController->MoveUp, 1, &newController->MoveUp);
								Win32ProcessXInputDigitalButton((newController->StickAverageY < -threshold) ? 1 : 0, &oldController->MoveDown, 1, &newController->MoveDown);

								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->ActionDown, XINPUT_GAMEPAD_A, &newController->ActionDown);
								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->ActionRight, XINPUT_GAMEPAD_B, &newController->ActionRight);
								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->ActionLeft, XINPUT_GAMEPAD_X, &newController->ActionLeft);
								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->ActionUp, XINPUT_GAMEPAD_Y, &newController->ActionUp);
								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->LeftShoulder, XINPUT_GAMEPAD_LEFT_SHOULDER, &newController->LeftShoulder);
								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->RightShoulder, XINPUT_GAMEPAD_RIGHT_SHOULDER, &newController->RightShoulder);
								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->Back, XINPUT_GAMEPAD_BACK, &newController->Back);
								Win32ProcessXInputDigitalButton(pad->wButtons, &oldController->Start, XINPUT_GAMEPAD_START, &newController->Start);
							}
							else
							{
								newController->IsConnected = false;
								// Controller is not connected
							}
						}

						thread_context thread = {};

						game_offscreen_buffer buffer = {};
						buffer.Memory = GlobalBackbuffer.Memory;
						buffer.Width = GlobalBackbuffer.Width;
						buffer.Height = GlobalBackbuffer.Height;
						buffer.Pitch = GlobalBackbuffer.Pitch;
						buffer.BytesPerPixel = GlobalBackbuffer.BytesPerPixel;

						if (win32State.InputRecordingIndex)
						{
							Win32RecordInput(&win32State, newInput);
						}

						if (win32State.InputPlayingIndex)
						{
							Win32PlayBackInput(&win32State, newInput);
						}
						game.UpdateAndRender(&thread, &gameMemory, newInput, &buffer);

						LARGE_INTEGER audioWallClock = Win32GetWallClock();
						real32 fromBeginToAudioSeconds = Win32GetSecondsElapsed(flipWallClock, audioWallClock);
						DWORD playCursor;
						DWORD writeCursor;
						if (SUCCEEDED(GlobalSecondaryBuffer->GetCurrentPosition(&playCursor, &writeCursor)))
						{
							if (!soundIsValid)
							{
								soundOutput.RunningSampleIndex = writeCursor / soundOutput.BytesPerSample;
								soundIsValid = true;
							}

							DWORD targetCursor = 0;
							DWORD bytesToWrite = 0;

							DWORD byteToLock = (soundOutput.RunningSampleIndex * soundOutput.BytesPerSample) % soundOutput.SecondaryBufferSize;
							DWORD expectedSoundBytesPerFrame = (int)((real32)(soundOutput.SamplesPerSecond * soundOutput.BytesPerSample) / gameUpdateHz);

							real32 secondsLeftUntilFlip = (targetSecondsPerFrame - fromBeginToAudioSeconds);
							DWORD expectedBytedUntilFlip = (DWORD)((secondsLeftUntilFlip / targetSecondsPerFrame) * (real32)expectedSoundBytesPerFrame);

							DWORD expectedFrameBoundaryByte = playCursor + expectedBytedUntilFlip;
							DWORD safeWriteCursor = writeCursor;
							if (safeWriteCursor < playCursor)
							{
								safeWriteCursor += soundOutput.SecondaryBufferSize;
							}
							Assert(safeWriteCursor >= playCursor);
							safeWriteCursor += soundOutput.SafetyBytes;
							bool32 audioCardIsLowLatency = (safeWriteCursor < expectedSoundBytesPerFrame);
							if (!audioCardIsLowLatency)
							{
								targetCursor = (writeCursor + expectedSoundBytesPerFrame + soundOutput.SafetyBytes);
							}
							else
							{
								targetCursor = (expectedFrameBoundaryByte + expectedSoundBytesPerFrame);
							}
							targetCursor = (targetCursor % soundOutput.SecondaryBufferSize);
							if (byteToLock > targetCursor)
							{
								bytesToWrite = soundOutput.SecondaryBufferSize - byteToLock + targetCursor;
							}
							else
							{
								bytesToWrite = targetCursor - byteToLock;
							}

							game_sound_output_buffer soundBuffer = {};
							soundBuffer.SamplesPerSecond = soundOutput.SamplesPerSecond;
							soundBuffer.SampleCount = bytesToWrite / soundOutput.BytesPerSample;
							soundBuffer.Samples = samples;
							game.GetSoundSamples(&thread, &gameMemory, &soundBuffer);


							Win32FillSoundBuffer(&soundOutput, byteToLock, bytesToWrite, &soundBuffer);
						}
						else
						{
							soundIsValid = false;
						}

						LARGE_INTEGER workCounter = Win32GetWallClock();
						real32 workSecondsElapsed = Win32GetSecondsElapsed(lastCounter, workCounter);

						real32 secondsElapsedForFrame = workSecondsElapsed;
						if (secondsElapsedForFrame < targetSecondsPerFrame)
						{
							if (sleepIsGranular)
							{
								DWORD sleepMS = (DWORD)(1000.0f * (targetSecondsPerFrame - secondsElapsedForFrame));
								if (sleepMS > 0)
								{
									Sleep(sleepMS);
								}
							}
							real32 testSecondsElapsedForFrame = Win32GetSecondsElapsed(lastCounter, Win32GetWallClock());
							//Assert(testSecondsElapsedForFrame < targetSecondsPerFrame);
							while (secondsElapsedForFrame < targetSecondsPerFrame)
							{
								secondsElapsedForFrame = Win32GetSecondsElapsed(lastCounter, Win32GetWallClock());
							}
						}
						else
						{
							// missed frame rate!
						}

						LARGE_INTEGER endCounter = Win32GetWallClock();
						real32 msPerFrame = 1000.0f * Win32GetSecondsElapsed(lastCounter, endCounter);
						lastCounter = endCounter;

						win32_window_dimension dimension = GetWindowDimension(windowHandle);
#if PROJECT_INTERNAL
						//Win32DebugSyncDisplay(&GlobalBackbuffer, ArrayCount(debugTimeMarkers), debugTimeMarkers, &soundOutput, targetSecondsPerFrame);
#endif
						Win32DisplayBufferInWindow(deviceContext, dimension.Width, dimension.Height, &GlobalBackbuffer, 0, 0, dimension.Width, dimension.Height);



						flipWallClock = Win32GetWallClock();

#if PROJECT_INTERNAL
						{
							win32_debug_time_marker* marker = &debugTimeMarkers[debugTimeMarkerIndex++];
							if (debugTimeMarkerIndex >= ArrayCount(debugTimeMarkers))
							{
								debugTimeMarkerIndex = 0;
							}
							marker->PlayCursor = playCursor;
							marker->WriteCursor = writeCursor;
						}
#endif


						game_input* temp = newInput;
						newInput = oldInput;
						oldInput = temp;

						int32 fps = 0;

						char buffer1[256];
						_snprintf_s(buffer1, sizeof(buffer1), "Milliseconds/frame %.02fms fps: %d \n", msPerFrame, fps);
						OutputDebugStringA(buffer1);
					}
				}


			}
		}
		else
		{
			// logging
		}
	}
	else {
		//logging
	}

	return(0);
}