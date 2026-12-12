#pragma once

// DXライブラリ / Effekseer の int ハンドルを自動解放するラッパー（RAII）
template <auto DeleteFunc>
class AutoHandle
{
public:
	AutoHandle(int handle = -1) : handle_(handle) {}
	~AutoHandle(void) { Reset(); }

	AutoHandle(const AutoHandle&) = delete;
	AutoHandle& operator=(const AutoHandle&) = delete;

	AutoHandle(AutoHandle&& other) noexcept : handle_(other.handle_)
	{
		other.handle_ = -1;
	}

	AutoHandle& operator=(AutoHandle&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			handle_ = other.handle_;
			other.handle_ = -1;
		}
		return *this;
	}

	AutoHandle& operator=(int newHandle)
	{
		if (handle_ != newHandle)
		{
			Reset();
			handle_ = newHandle;
		}
		return *this;
	}

	void Reset(void)
	{
		if (handle_ != -1)
		{
			DeleteFunc(handle_);
			handle_ = -1;
		}
	}

	operator int(void) const { return handle_; }
	bool IsValid(void) const { return handle_ != -1; }

private:
	int handle_;
};