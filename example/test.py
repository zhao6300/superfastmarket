import multiprocessing
from multiprocessing import shared_memory
import pickle

class SharedMemoryDatabase:
    """
    SharedMemoryDatabase 类用于实现一个基于共享内存的内存数据库。

    该类提供了 `put` 和 `get` 方法，用于将键值对存储到共享内存数据库中和从共享内存数据库中获取值。
    """
    def __init__(self, size=1024):
        self.size = size
        self.shm = shared_memory.SharedMemory(create=True, size=self.size)
        self.lock = multiprocessing.Lock()
        self.db = {}

    def put(self, key, value):
        """
        将键值对存储到共享内存数据库中。

        :param key: 键
        :param value: 值
        """
        with self.lock:
            self.db[key] = value
            serialized_db = pickle.dumps(self.db)
            if len(serialized_db) > self.size:
                raise ValueError("Shared memory size exceeded")
            self.shm.buf[:len(serialized_db)] = serialized_db
            print(f"Put: {key} -> {value}")

    def get(self, key):
        """
        从共享内存数据库中获取值。

        :param key: 键
        :return: 值，如果键不存在则返回 None
        """
        with self.lock:
            serialized_db = bytes(self.shm.buf[:self.size]).rstrip(b'\x00')
            self.db = pickle.loads(serialized_db)
            value = self.db.get(key, None)
            print(f"Get: {key} -> {value}")
            return value

    def close(self):
        self.shm.close()
        self.shm.unlink()

def worker_put(db, key, value):
    db.put(key, value)

def worker_get(db, key):
    db.get(key)

if __name__ == "__main__":
    db = SharedMemoryDatabase(size=4096)

    # 创建多个进程进行并发操作
    processes = []

    # 向数据库中插入数据
    for i in range(5):
        p = multiprocessing.Process(target=worker_put, args=(db, f"key{i}", f"value{i}"))
        processes.append(p)
        p.start()

    # 等待所有插入操作完成
    for p in processes:
        p.join()

    # 清空进程列表
    processes.clear()

    # 从数据库中获取数据
    for i in range(5):
        p = multiprocessing.Process(target=worker_get, args=(db, f"key{i}"))
        processes.append(p)
        p.start()

    # 等待所有获取操作完成
    for p in processes:
        p.join()

    db.close()